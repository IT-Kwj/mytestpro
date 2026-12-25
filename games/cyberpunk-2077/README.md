# Cyberpunk 2077

Title ID `0400DDB020648000`, update v262144. Added automatically when [nxnative](https://github.com/seedds/nxnative) added its profile: see [nxnative's notes on it](https://github.com/seedds/nxnative/tree/d9d00c02a920515835e847c1c0f5779de673a0f4/dm/games/0400DDB020648000) for how far it plays and on which Mac.

Built with nxnative's own builder at the commit `game.json` names (fetched once into `./engines`), with Hermit's front end added (`tools/engine/patch.py`): the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

| What | |
|---|---|
| Profile and notes | [nxnative `dm/games/0400DDB020648000`](https://github.com/seedds/nxnative/tree/d9d00c02a920515835e847c1c0f5779de673a0f4/dm/games/0400DDB020648000) |
| Dump | a `.nup`, or a folder with `base/` and `updates/262144/` (nxnative only) |

## MacNativeGames build (`games/cp77`)

[MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 (MIT) also builds this game, on its own runtime and Metal renderer ([`games/cp77`](https://github.com/ly05010419/MacNativeGames/tree/main/games/cp77)). nxnative stays the default. It is very early and **not built through Hermit yet**: only the garage scene of the Nomad opening is described as playable (1080p, with MetalFX).

It uses its own settings (Hermit's overlay and key-2 settings are not added). It builds from the game's `.nup` only (update v262144), not a dump folder, without keys. Needs about 100 GB free, Homebrew's `python@3.14` and Xcode (`./hermit.py build "<your .nup>" --engine macnativegames`).

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): this game's own list of shaders and pipelines players have met, for this engine version only. It starts empty: when you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: choose your dump folder on the **Builds** page and press **Build**. In Terminal:

```bash
./hermit.py build "<your dump folder>"
```
