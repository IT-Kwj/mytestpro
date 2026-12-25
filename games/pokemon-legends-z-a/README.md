# Pokémon Legends: Z-A

Title ID `0100F43008C44000`. A **Switch** game: built from your own copy's `.xci` / `.nsp` files with your own `prod.keys` (see [LEGAL.md](../../LEGAL.md)). Versions: 2.0.2.

Added automatically from [nxnative](https://github.com/seedds/nxnative)'s profile: see [its notes](https://github.com/seedds/nxnative/tree/d9d00c02a920515835e847c1c0f5779de673a0f4/dm/games/0100F43008C44000) for how far it plays and on which Mac. Built with nxnative's builder at the commit `game.json` names, with Hermit's front end: the game starts at once, **key 1** is the performance overlay and **key 2** the settings.

## MonZaMac build

[MonZaMac](https://github.com/lucabravi/MonZaMac) (MIT) is its own port of this game, made separately from nxnative and based on [ZA Recomp](https://github.com/Hexveil404/PokeZ-ARecomp). Per its author it plays from the intro through the story, battles, menus, saves and the Mega Dimension DLC, at about 60 fps at 1.5x resolution on an M5. Hermit installs its **online edition**, which plays the same as the standard app offline and adds **Play online**.

It comes as one ready-made app with no game inside, so this build works differently from the others:

1. Hermit downloads MonZaMac's **v0.4.8** online release (`MonZaMac-v0.4.8-Online-macOS.dmg`, 113 MB) and checks it against the SHA-256 `game.json` pins. A file that doesn't match is removed and nothing is installed.
2. Hermit installs it as this game's app. Open it from the Library.
3. In MonZaMac, choose **Set up game files**, confirm you own the game, and pick your base game, update **2.0.2** and `prod.keys`, or a Switch 2 Edition `.nup` of this game. MonZaMac builds the game on your Mac from them (allow about 27 GB). Hermit doesn't do this step for you.

| What | |
|---|---|
| Settings | MonZaMac's own menu (**F1**): resolution from 25% to 4x, Dynamic, SMAA, MetalFX upscaling, anisotropic filtering, bigger shadows, a 60 fps mode, optional frame generation. Hermit's overlay and key-2 settings are not added |
| Online play | **Play online** uses [Lumiose Online](https://github.com/lucabravi/MonZaMac/blob/main/docs/online-lumiose.md), a separate fan-run service that neither MonZaMac nor Hermit runs. The first press asks your permission; MonZaMac then downloads Lumiose Online's add-on for the game, checks it against the fingerprint they publish, and connects to their server. Nothing goes online unless you press it |
| Texture mods | One folder per mod in MonZaMac's data folder: `~/Library/Application Support/com.monzamac.app/mods/<mod>/romfs`. A folder whose name starts with `_` is off. Mods are off while you play online |
| Switch 2 Edition | A `.nup` whose program is this game's (`0100F43008C44000`) works: its code is the same as 2.0.2's. The Switch 2 program (`0400F43008C44001`) has its own code, which MonZaMac doesn't take |
| Saves | MonZaMac's own, in `~/Library/Application Support/com.monzamac.app`. **Saves › Import a save** takes a folder with a Z-A save (a JKSV backup, a copy from a console or an emulator) |
| Updates | The pinned release only: the update bot does not move it (`"check": "never"`). A new release is pinned by hand with its SHA-256 |
| Notarization | MonZaMac's app is not notarized by Apple: the first open may need **System Settings › Privacy & Security › Open Anyway** |

```bash
./hermit.py build "<the game's .xci or .nsp, or its folder, or the .nup>" --keys <path of prod.keys> --engine monzamac
```

## Shared shader list

[`shader_list.tsv`](shader_list.tsv): shaders and pipelines players have met. When you close the game, the app offers to send what it built.

## How it runs on players' Macs

[`reports.tsv`](reports.tsv): every report that names the Mac. Tell others how it ran with the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form.

## Build

In the Hermit app: **+ Build game**, choose the game's file (or the folder with its base game, update and DLC), then your `prod.keys`. In Terminal:

```bash
./hermit.py build "<the game's .xci or .nsp, or its folder>" --keys <path of prod.keys>
```
