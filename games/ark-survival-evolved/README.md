# ARK: Survival Evolved

Title ID `0100D4A00B284000`. A **Switch** game: built from your own copy's `.xci` / `.nsp` files with your own `prod.keys` (see [LEGAL.md](../../LEGAL.md)). Version 2.0.15 (update v1114112).

Built with [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 (MIT): its [`games/ark`](https://github.com/ly05010419/MacNativeGames/tree/main/games/ark) port, at the commit `game.json` names, run through that port's own builder. **Not built through Hermit yet.** Its contributor reports that TheIsland, Scorched Earth, Aberration, Extinction, Ragnarok and Genesis Part 1 and 2 load and play in single player, with all eight DLC packs. Online play is unavailable.

- Needs version **2.0.15**: a card image that holds the update, or the base game and its update file. DLC files next to them are included.
- It has its own runtime, so Hermit's overlay and key-2 settings are not added. **Key 1** opens its settings: frame rate limit (30 to 120, or none), quality, picture scale and MetalFX. It can be played with a controller or with keyboard and mouse.
- Needs Homebrew's `python@3.14` and Xcode.
- Saves: `~/Library/Application Support/MacNativeGames/ARK`.

## Build

In the Hermit app: **+ Build game**, choose the game's file (or the folder with its base game, update and DLC), then your `prod.keys`. In Terminal:

```bash
./hermit.py build "<the game's .xci or .nsp, or its folder>" --keys <path of prod.keys>
```

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.
