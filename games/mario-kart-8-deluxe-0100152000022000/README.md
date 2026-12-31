# Mario Kart 8 Deluxe

Title ID `0100152000022000`. A **Switch** game: built from your own copy's `.xci` / `.nsp` files with your own `prod.keys` (see [LEGAL.md](../../LEGAL.md)). Versions: 4.0.0, 4.0.1.

Added automatically from [nxnative](https://github.com/seedds/nxnative)'s profile: see [its notes](https://github.com/seedds/nxnative/tree/6623313eb32427dfa79a636a158aca5632f87f87/dm/games/0100152000022000) for how far it plays and on which Mac. Built with nxnative's builder at the commit `game.json` names, with Hermit's front end: the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): shaders and pipelines players have met. When you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: **+ Build game**, choose the game's file (or the folder with its base game, update and DLC), then your `prod.keys`. In Terminal:

```bash
./hermit.py build "<the game's .xci or .nsp, or its folder>" --keys <path of prod.keys>
```

## LAN build

```bash
./hermit.py build "<the game's folder>" --engine nxnative-lan --lan \
  --keys <path of prod.keys> --icon "<logo.png>"
```

The LAN build follows the Splatoon Raiders LAN logic: local LAN, Eglantine public rooms and direct IP/port only, with no Nextendo entry. The game's native LAN Play is enabled from the main menu with `L + R + left-stick click`. See [mario-kart-8-deluxe-lan-development.md](../../docs/mario-kart-8-deluxe-lan-development.md).
