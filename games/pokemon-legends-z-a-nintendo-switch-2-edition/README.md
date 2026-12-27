# Pokémon Legends: Z-A – Nintendo Switch 2 Edition

Title ID `0400F43008C44001`, base game. Added automatically when [nxnative](https://github.com/seedds/nxnative) added its profile: see [nxnative's notes on it](https://github.com/seedds/nxnative/tree/55bd0d917563dabc13fe73bcbaf5a1c6a84c7def/dm/games/0400F43008C44001) for how far it plays and on which Mac.

Built with nxnative's own builder at the commit `game.json` names (fetched once into `./engines`), with Hermit's front end added (`tools/engine/patch.py`): the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

| What | |
|---|---|
| Profile and notes | [nxnative `dm/games/0400F43008C44001`](https://github.com/seedds/nxnative/tree/55bd0d917563dabc13fe73bcbaf5a1c6a84c7def/dm/games/0400F43008C44001) |
| Dump folder | `base/` (exefs and romfs) |

## MonZaMac

Switch 2 Edition dumps come in two kinds, and Hermit sorts them by the program inside:

- **This page:** the Switch 2 program (`0400F43008C44001`), which has its own game code. Only nxnative builds it. [MonZaMac](https://github.com/lucabravi/MonZaMac) refuses this file.
- **[Pokémon Legends: Z-A](../pokemon-legends-z-a/README.md):** a `.nup` whose program is the Switch game's (`0100F43008C44000`). Its code is the same as the Switch game's 2.0.2, so both nxnative and MonZaMac build it there, as they do from the Switch files.

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): this game's own list of shaders and pipelines players have met, for this engine version only. It starts empty: when you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: choose your dump folder on the **Builds** page and press **Build**. In Terminal:

```bash
./hermit.py build "<your dump folder>"
```
