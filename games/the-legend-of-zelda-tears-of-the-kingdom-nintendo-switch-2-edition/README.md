# The Legend of Zelda: Tears of the Kingdom – Nintendo Switch 2 Edition

Title ID `0400F2C0115B6001`, version 1.4.3 (its dump holds it as the base game, with no separate update). Added automatically when [nxnative](https://github.com/seedds/nxnative) added its profile: see [nxnative's notes on it](https://github.com/seedds/nxnative/tree/00c3517af5eabb1488442e2812d3757c371ad24a/dm/games/0400F2C0115B6001) for how far it plays and on which Mac.

Built with nxnative's own builder at the commit `game.json` names (fetched once into `./engines`), with Hermit's front end added (`tools/engine/patch.py`): the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

| What | |
|---|---|
| Profile and notes | [nxnative `dm/games/0400F2C0115B6001`](https://github.com/seedds/nxnative/tree/00c3517af5eabb1488442e2812d3757c371ad24a/dm/games/0400F2C0115B6001) |
| Dump | a `.nup`, or a folder with `base/` (exefs and romfs; nxnative only) |

## MacNativeGames build (`games/totk2`)

[MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 (MIT) also builds this edition, on its own Tears of the Kingdom runtime and Metal renderer ([`games/totk2`](https://github.com/ly05010419/MacNativeGames/tree/main/games/totk2), [its notes](https://github.com/ly05010419/MacNativeGames/blob/main/docs/ns2-port.md)). It is early and **not built through Hermit yet**: its author loaded ten saves from the Switch version into the world and played it briefly by hand, not through the game, at about 98 fps standing at Lookout Landing on an M6.

It uses its own settings (Hermit's overlay and key-2 settings are not added): resolution from 720p to 4K, with MetalFX. Its app and saves are kept apart from the Switch version's. It builds from the game's `.nup` only, not a dump folder, without keys; needs Homebrew's `python@3.14` and Xcode with its Metal toolchain (`./hermit.py build "<your .nup>" --engine macnativegames`).

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): this game's own list of shaders and pipelines players have met, for this engine version only. It starts empty: when you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: choose your dump folder on the **Builds** page and press **Build**. In Terminal:

```bash
./hermit.py build "<your dump folder>"
```
