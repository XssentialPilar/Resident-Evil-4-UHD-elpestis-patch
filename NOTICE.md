# Third-party notices

Elpestis Patch is a community project by Diego Porro (XssentialPilar). Resident Evil 4 and its original executable, game data, artwork, and audio belong to their respective owners. Install the patch over your own copy of the Steam game.

The three images in [docs/media](docs/media) are gameplay screenshots from the Steam edition, captured during patch development. They retain their original 1920 × 1200 framing and were encoded as JPEGs for this repository. The game and its visuals belong to Capcom and the respective rights holders. This is an independent community project.

## re4_tweaks

`src/options` contains an altered compatibility build and selected adaptations from [re4_tweaks 1.9.1](https://github.com/nipkownix/re4_tweaks/releases/tag/1.9.1), by nipkow and contributors. It includes Elpestis Patch's native options and integrates with its engine changes. The upstream terms and copyright notice are in [licenses/re4_tweaks.txt](licenses/re4_tweaks.txt).

The language integration draws on function references from [emoose's RE4 UHD research database](https://github.com/emoose/re4-research/issues/3).

## Inno Setup

The installer uses [Inno Setup](https://jrsoftware.org/inno-setup) by Jordan Russell and Martijn Laan. The Chinese wizard language files in `src/setup/languages` are from the Inno Setup 6.7.3 source distribution. They retain their upstream notices and are covered by [licenses/inno-setup.txt](licenses/inno-setup.txt).
