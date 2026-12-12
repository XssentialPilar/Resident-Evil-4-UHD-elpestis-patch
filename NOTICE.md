# Third-party notices

Elpestis Patch is a community project by Diego Porro (XssentialPilar). Resident Evil 4 and its original executable, game data, artwork, and audio belong to their respective owners. Install the patch over your own copy of the Steam game.

The [village trail](docs/media/village-trail.png) screenshot is the original PNG captured with Elpestis Patch v1.0.6. The [typewriter](docs/media/typewriter.jpg) and [window](docs/media/window.jpg) screenshots were captured during development and encoded as JPEGs. All three show the Steam edition at 1920 × 1200. The [spatial audio illustration](docs/media/spatial-audio.jpg) is an AI-generated diagram of the patch's acoustic model. The game and its visuals belong to Capcom and the respective rights holders. This is an independent community project.

## re4_tweaks

`src/options` contains an altered compatibility build and selected adaptations from [re4_tweaks 1.9.1](https://github.com/nipkownix/re4_tweaks/releases/tag/1.9.1), by nipkow and contributors. It includes Elpestis Patch's native options and integrates with its engine changes. The upstream terms and copyright notice are in [licenses/re4_tweaks.txt](licenses/re4_tweaks.txt).

The language integration draws on function references from [emoose's RE4 UHD research database](https://github.com/emoose/re4-research/issues/3).

## PlayStation controller artwork

The PlayStation symbols and controller illustrations are adapted from the *PlayStation Buttons pack for RE4 HD project 1.1* (`HDproject1.1 - BUTTONS PS(v2-fix).rar`). The [artwork guide](docs/PLAYSTATION.md) describes the source fingerprints and extraction process. The archive and full HD Project interface are excluded. PlayStation, DualShock and DualSense are trademarks of Sony Interactive Entertainment. Xbox is a trademark of Microsoft. This community patch is independent of those companies.

The optional extraction tool uses the separate [re4-lfs-memory](https://github.com/kreedyk/re4-lfs-memory/tree/751ac9b56e19aabaed57fca972256eb2485c1e32) header by kreedyk. That dependency is used only for regenerating artwork.

## Controller runtime

The installer includes the unmodified x86 runtime from [SDL 3.4.22](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.22), renamed to `Elpestis-SDL3.dll`. Its license is installed alongside it as `Elpestis-SDL3-LICENSE.txt`. The [catalog generator](tools/controller_ids.py) extracts numeric product IDs from [SDL](https://github.com/libsdl-org/SDL/blob/b08d543fe2fc7995e51dceb481cbc71fc7ad609c/src/joystick/controller_list.h) and [SDL GameControllerDB](https://github.com/gabomdq/SDL_GameControllerDB/blob/7593c5fe37f730b9a0dba7f60e1cb2d22ee6e4de/gamecontrollerdb.txt). See the [controller guide](docs/CONTROLLERS.md#routing-and-validation) for source verification and device coverage.

## Inno Setup

The installer uses [Inno Setup](https://jrsoftware.org/inno-setup) by Jordan Russell and Martijn Laan. The Chinese wizard language files in `src/setup/languages` are from the Inno Setup 6.7.3 source distribution. They retain their upstream notices and are covered by [licenses/inno-setup.txt](licenses/inno-setup.txt).
