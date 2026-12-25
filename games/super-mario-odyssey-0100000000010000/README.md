# Super Mario Odyssey

Title ID `0100000000010000`. A **Switch** game: built from your own copy's `.xci` / `.nsp` files with your own `prod.keys` (see [LEGAL.md](../../LEGAL.md)). Versions: 1.4.1.

Added automatically from [nxnative](https://github.com/seedds/nxnative)'s profile: see [its notes](https://github.com/seedds/nxnative/tree/0e1eb3e63f280b3e6d73c97977d865ad628f4391/dm/games/0100000000010000) for how far it plays and on which Mac. Built with nxnative's builder at the commit `game.json` names, with Hermit's front end: the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

## MacNativeGames build (`games/odyssey`)

[MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 (MIT) also builds this game, on its own runtime and Metal renderer ([`games/odyssey`](https://github.com/ly05010419/MacNativeGames/tree/main/games/odyssey)). nxnative stays the default. It is a community port, early and **not built through Hermit yet**. In its own tests it held 60 fps in the Wooded Kingdom at 2560x1440 on an M1 Max; later kingdoms are not checked.

- Plays the base game with update **1.3.0 or 1.4.1**: a card image or `.nsp` holding both, or the base `.nsp` and the update `.nsp`. Needs your Switch's **firmware** for the system fonts, Homebrew's `python@3.14` and Xcode.
- **The app ends a session after 20 minutes on purpose:** longer runs of its renderer once crashed macOS's graphics driver, and longer sessions have not been checked again. `session-minutes.txt` in `~/Library/Application Support/MacNativeGames/Odyssey` changes the limit, at your own risk.
- It uses its own settings on **key 1** (FPS graph, picture size, MetalFX); Hermit's overlay and key-2 settings are not added.

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): shaders and pipelines players have met. When you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: **+ Build game**, choose the game's file (or the folder with its base game, update and DLC), then your `prod.keys`. In Terminal:

```bash
./hermit.py build "<the game's .xci or .nsp, or its folder>" --keys <path of prod.keys>
```
