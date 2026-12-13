# PlayStation prompts · v1.0.9

The Windows installer includes the PS4-style button artwork in the companion DLL. Use a supported controller to switch prompts while playing or browsing the menus. The patch keeps your button assignments and supports all three native layouts.

See [PlayStation controller support](CONTROLLERS.md) for device routing, USB and Bluetooth setup, motion, touch and feedback settings.

## Behavior

* The active gamepad chooses the presentation. The Controls row, its help text and the reload hint follow the selected game language. Mouse movement restores mouse legends and keeps the last gamepad's name and layout diagram. Options and Brightness show the active device's confirm and back buttons where the stock interface uses Enter and Esc. An Xbox input returns both controller strings to the game's own localization lookup.
* DirectInput matches the active product GUID against a catalog of Sony, licensed and adapter IDs. The HID module also assigns supported PlayStation controllers to free input slots. For XInput the game provides the slot that changed. The companion queries [Steam Input](https://partner.steamgames.com/doc/api/ISteamInput#GetControllerForGamepadIndex) for the handle and device type on that slot. The last active input determines which icons are shown.
* A mapper that exposes only an anonymous virtual Xbox controller can hide the physical model. In Bin32/dinput8.ini under [CONTROLLER], PromptStyle=auto is the default. PromptStyle=playstation forces the PlayStation set for all gamepads. PromptStyle=original disables the replacement. Restart after editing the file. Changing pads during play requires no restart.
* PromptTrace=1 enables diagnostic records in dinput8.ini.prompts.log next to the DLL. The normal setting is off.

## Checking the active device

Open **Options → Controls** and press a PlayStation button. Check the controller name, its help text and the button symbols. Move the mouse, then use an Xbox pad to check both transitions. If every pad shows the same icons, check `PromptStyle` first.

The [per-slot and per-product overrides](CONTROLLERS.md#local-settings) change which symbols appear. Motion and vibration depend on the input path. Use the [connection guide](CONTROLLERS.md#connecting-a-controller) if the symbols look correct but sensors are unavailable.

## Coverage and boundaries

The resource manifest records SHA-256, dimensions, positions and source offsets. There are 120 distinct mixed or individual prompt textures, 70 instruction textures, 8 control diagrams, 8 controller help textures and 14 tutorial examples. Multiple locales and quality levels can share the same binary. The pack retains per-layout callouts and per-lesson highlights. Text, keyboard pages, ordinary scene textures and game logic remain under game control.

The companion prepares the alternate during texture creation. The menu, sprite and gameplay renderers select the appropriate resource before the game caches its texture binding. For a decoded menu font without a pack header, the patch checks the atlas dimensions and samples all four face buttons before creating an alternate. Alternate lifetimes follow their Direct3D owners. This trades some load time and texture memory for a switch that requires no decoding or debounce timer. A failed conversion or an unknown texture keeps the original artwork. Other texture packs require a separate manifest. All supported devices use the supplied PS4-style drawings.

## Optional artwork rebuild and device tests

The [standard release build](BUILD.md) uses the ready-to-build artwork in `src/prompts/atlas.png` and its matching `atlas-layout.inc`. Only the following optional procedure needs the original art pack. It reconstructs both inputs from measured regions in the archive and game textures, then checks them against the repository.

Use the compiler in [BUILD.md](BUILD.md), Python 3.12 and Pillow 13.0.0. Extract the supplied archive locally. Its SHA-256 is `00837441fbe1fce501dc83e263aafbc423923e9e8e45b946991ee1a0c7adf77f`. The pack and game paths below each contain a BIO4 directory. Obtain the standalone [re4-lfs-memory header](https://github.com/kreedyk/re4-lfs-memory/tree/751ac9b56e19aabaed57fca972256eb2485c1e32) for the build helper. The helper is separate from the companion.

```powershell
New-Item -ItemType Directory -Force dist/ps-dev
x86_64-w64-mingw32-clang++ -std=c++17 -O2 -static -municode -I C:/Dev/re4-lfs-memory tools/read_prompt_lfs.cpp -o dist/ps-dev/read.exe
python tools/build_prompts.py --pack-only --reader dist/ps-dev/read.exe --pack "C:/Dev/HDproject1.1 - BUTTONS PS" --originals "D:/SteamLibrary/steamapps/common/Resident Evil 4"
i686-w64-mingw32-clang++ -std=c++17 -O2 -static -I dist/ps-dev tests/ps-prompts.cpp -lbcrypt -ld3d9 -o dist/ps-dev/check.exe
& ./dist/ps-dev/check.exe dist/ps-dev/cache
```

The `--pack-only` flag generates the texture test inputs. Use the [release builder](BUILD.md#build-the-installer) to compile the full companion with HID support. The artwork rebuild uses local game data for the original backgrounds behind printed buttons. The extraction cache is disposable. Use the release installer to update, verify or remove the patch.

The test exercises simulated identity changes, all translated controller labels, texture matching, rejection of changed input bytes, mip-level counts, restoration and pixel containment. A real controller test is still needed for physical device recognition and input-to-display latency. Check both directions with two controllers, including analog input while the Controls page stays open, all three layouts, QTEs, map, inventory, rankings, tutorials, language changes and device reconnection.
