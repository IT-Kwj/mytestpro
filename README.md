# Hermit

**Play your Nintendo Switch and Switch 2 games natively on your Mac.** Hermit is a Mac app that turns **your own game dump** into a normal, double-clickable Mac game: choose your game, press Build, play.

Hermit was called switch2mac until version 0.5.0: older links still lead here, `./switch2mac.py` still works (it runs `hermit.py`), and a few names inside keep the old name.

It is not an emulator, and it contains no game, key or Nintendo artwork: you bring your own copy, and what it builds stays on your Mac. Hermit is an independent, non-commercial fan project, not affiliated with Nintendo ([LEGAL.md](LEGAL.md)).

The game's own Arm code runs directly on Apple silicon, its system calls go to a native runtime, and its graphics are translated to Metal ahead of time. Hermit picks the best build of each game for your Mac (chip and memory), based on how each build ran on players' Macs.

## The Hermit app

A Mac app that builds your games for you: choose your game, press **Build**, and it lands in Applications.

- **Library:** your games as 3D game cases (Carousel, Flipbook or Stack), as covers or as a row of banners. Click a case to open it (its cartridge and booklet slide out), click the booklet to read about the game, click the case again to play. Drag, scroll, use the arrow keys or a controller. Box fronts and eShop banners are downloaded onto your Mac when the app runs (see [LEGAL.md](LEGAL.md)); none are stored here.
- **Several builds per game:** nxnative, azmasm's build, MacNativeGames and community ports. The app picks the one that runs best on **Your Mac** (chip, memory, macOS), from how each build ran on players' Macs.
- **Switch and Switch 2:** Switch 2 dumps need no keys; Switch games are built with your own `prod.keys`, with their update and DLC.
- **What's New, Performance and updates:** game fixes arrive by themselves; every play session's frame rate and memory is kept, and can be shared as a report.
- **Light while you play:** Hermit lets go of its pictures while a game runs, or closes and opens again after (Settings › Hermit Mode).

1. **Download** `Hermit-<version>.pkg` from [Releases](https://github.com/azmasm/hermit/releases/latest) and open it.
2. **Allow it once.** macOS says it could not verify the installer (Hermit is not signed with a paid Apple Developer ID): click **Done**, open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**. The installer puts **Hermit** in your Applications folder, and it opens normally from then on. You only do this once: the app updates itself after that.
3. **Follow the setup.** It checks your Mac and tells you what to install: **Xcode** (free, App Store) with its **Metal Toolchain**, and the **.NET 10 SDK** ([dot.net](https://dot.net)). Python and the other build tools are inside the app.
4. **Build a game.** Press **+ Build game** and choose your game (a dump folder, a `.nup`, or a Switch game's `.nsp` / `.xci`). The app names the game, shows **Your Mac** and the build it recommends, and how that build ran on other Macs. Press **Build**. It takes 20 minutes to a few hours the first time, depending on the game, and needs 20-250 GB free while it builds (each game's page says).
5. **Play** from the app's **Library** or from Applications. The very first start waits 1-3 minutes with no window while macOS checks the new app: wait, don't open it twice. In the game, **1** shows the performance overlay and **2** the settings.

The app keeps itself and its game list up to date: new games and fixes arrive when you open it.

> **You need:** a Mac with Apple silicon and **macOS 26 or later**, and a dump of a game you own. Switch 2 games need no keys; Switch 1 games are built with your own `prod.keys`, which Hermit only passes to the builder (see [LEGAL.md](LEGAL.md)). Hermit itself decrypts nothing. This repository holds no game content, and what the build makes must not be shared. See [LEGAL.md](LEGAL.md).

## Games

| Game | Version | Built with | Status | Page |
|---|---|---|---|---|
| Mario Kart World | 1.0.0 | [azmasm's build](https://github.com/azmasm/hermit-builds) | Plays start to finish: menus, Grand Prix, free roam, traffic, movies; ~58 fps in races on an M1 Max (Performance mode), 2560x1440. **16 GB Macs may not run it smoothly** (see below) | [games/mario-kart-world](games/mario-kart-world) |
| Donkey Kong Bananza | update v458752 | [nxnative](https://github.com/seedds/nxnative) | nxnative reports: plays at **60 fps on an M4 Pro** through the first level's opening areas (busy scenes dip to 30 for a few seconds). | [games/donkey-kong-bananza](games/donkey-kong-bananza) |
| Pokémon Pokopia | v327680, 2.0.1 | xFractals' [pokopia-native](https://github.com/azmasm/pokopia-native) (default; kept as its last available version), [horizon-nx2](https://github.com/joaoalvess/horizon-nx2) by joaoalvess (MacBook Airs and 16 GB Macs), or [nxnative](https://github.com/seedds/nxnative)'s (2.0.1 only, hours of shader building) | A player reports **30 fps on a MacBook Air M3 (16 GB)** at 3440x1440 with pokopia-native, "runs well". | [games/pokemon-pokopia](games/pokemon-pokopia) |
| Yoshi and the Mysterious Book | update v131072 (1.0.2) | [nxnative](https://github.com/seedds/nxnative) | nxnative reports: plays at **60 fps on a 16 GB M6** through the first habitat, a save and a reload. About 133,000 shaders: a full build can take many hours. | [games/yoshi-and-the-mysterious-book](games/yoshi-and-the-mysterious-book) |
| Splatoon Raiders | update v65536 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | nxnative reports: plays at **60 fps on an M4 Pro** through the first level. A player's **16 GB M2 Air** swapped and slowed to about 1 fps after 5 minutes (open). MacNativeGames also has an early port (`games/splr`, not built through Hermit yet). | [games/splatoon-raiders](games/splatoon-raiders) |
| Hyrule Warriors: Age of Imprisonment | update v196608 | [nxnative](https://github.com/seedds/nxnative) | nxnative reports: plays into the first field on a **16 GB M6** (frame median 16.6 ms, frequent long frames); battles not reached. A **Mac Studio M5 Max** froze the display (open). About 102,000 shaders. | [games/hyrule-warriors-age-of-imprisonment](games/hyrule-warriors-age-of-imprisonment) |
| Fire Emblem Fortune's Weave | v131072 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | nxnative reports: plays through the first battle map at **60 fps** (120 offered; 30 as shipped). MacNativeGames also has its own port (`games/fefw`, not built through Hermit yet). | [games/fire-emblem-fortunes-weave](games/fire-emblem-fortunes-weave) |
| Mario Tennis Fever | update v327680 (1.1.1) | [nxnative](https://github.com/seedds/nxnative) | nxnative reports: **60 fps on an M4 Pro** in Free Play matches. A player's **M3 Pro (18 GB)** gets 30-45 fps in Adventure exploration, with black outdoor textures (open). | [games/mario-tennis-fever](games/mario-tennis-fever) |
| Star Fox | update v131072 | [nxnative](https://github.com/seedds/nxnative) | nxnative reports: plays on an **M4 Pro (48 GB)** through the title, the prologue and the tutorial flight at **56-60 fps**. About 2,900 shaders, a short build. | [games/star-fox](games/star-fox) |
| Kirby Air Riders | update v458752 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8feddfeeb6268923d66b64a6e15efeb9b2901cf9/dm/games/040077201BE50000). | [games/kirby-air-riders](games/kirby-air-riders) |
| The Legend of Zelda: Ocarina of Time | update v131072 | [azmasm's build](https://github.com/azmasm/hermit-builds/tree/ocarina) on M1 / M2 with 32 GB+, [nxnative](https://github.com/seedds/nxnative) or [kid-with-sword-remake](https://github.com/cheemu21/kid-with-sword-remake) elsewhere; also [MacNativeGames](https://github.com/ly05010419/MacNativeGames)' own port | About 50-55 fps through Kokiri Forest and Hyrule Field on an M1 Max with azmasm's build (or a steady 30 drawn / 60 shown with Frame generation at 1920x1080). Can still crash entering a new area after a long session (every build). | [games/the-legend-of-zelda-ocarina-of-time](games/the-legend-of-zelda-ocarina-of-time) |
| Super Mario 3D World + Bowser's Fury (Switch) | 1.2.2 (update v262144) | [nxnative](https://github.com/seedds/nxnative) | From nxnative's profile. Built with your own `prod.keys`. | [games/super-mario-3d-world-bowsers-fury](games/super-mario-3d-world-bowsers-fury) |
| Super Mario Bros. Wonder (Switch) | 1.0.0, 1.0.1 or 1.2.1 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Plays at 60 fps on an M1 Max. Built with your own `prod.keys`. | [games/super-mario-bros-wonder](games/super-mario-bros-wonder) |
| Super Smash Bros. Ultimate (Switch) | 1.0.0 with update 13.0.2 or 13.0.5 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port. Built with your own `prod.keys`. | [games/super-smash-bros-ultimate](games/super-smash-bros-ultimate) |
| Ori and the Blind Forest: Definitive Edition (Switch) | 1.0.1 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port. Built with your own `prod.keys`. | [games/ori-and-the-blind-forest-definitive-edition](games/ori-and-the-blind-forest-definitive-edition) |
| Octopath Traveler 0 (Switch) | 1.0.3, 1.0.4 or 1.0.5 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, work in progress; up to 120 fps. Built with your own `prod.keys`. | [games/octopath-traveler-0](games/octopath-traveler-0) |
| Metroid Dread (Switch) | 1.0.0 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, early. Built with your own `prod.keys`. | [games/metroid-dread](games/metroid-dread) |
| Kirby and the Forgotten Land (Switch) | 1.0.0 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, early. Built with your own `prod.keys`. | [games/kirby-and-the-forgotten-land](games/kirby-and-the-forgotten-land) |
| Mario vs. Donkey Kong (Switch) | 1.0.1 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, early. Built with your own `prod.keys`. | [games/mario-vs-donkey-kong](games/mario-vs-donkey-kong) |
| ARK: Survival Evolved (Switch) | 2.0.15 (update v1114112) | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port: its contributor reports the single-player maps and all eight DLC packs play. Not built through Hermit yet. Built with your own `prod.keys`. | [games/ark-survival-evolved](games/ark-survival-evolved) |
| Super Mario Odyssey (Switch) | 1.4.1 (MacNativeGames: 1.3.0 or 1.4.1) | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | From nxnative's profile. MacNativeGames also has an early community port that ends a session after 20 minutes (not built through Hermit yet). Built with your own `prod.keys`. | [games/super-mario-odyssey-0100000000010000](games/super-mario-odyssey-0100000000010000) |
| WORLDEND SYNDROME (Switch) | 1.0.0 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, experimental: played to the end of the first loop, not every route. Built with your own `prod.keys`. | [games/worldend-syndrome](games/worldend-syndrome) |
| 明星三缺一 2013 (Switch) | 1.0.0 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Early: the title, the menus and a game of mahjong at the game's 30 fps. Built with your own `prod.keys`. | [games/ming-xing-san-que-yi-2013](games/ming-xing-san-que-yi-2013) |
| Tomodachi Life: Living the Dream (Switch) | 1.0.0 | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Community port, experimental: the start, menus and an island played; photos and long sessions not checked yet. Built with your own `prod.keys`. | [games/tomodachi-life-living-the-dream](games/tomodachi-life-living-the-dream) |
| The Legend of Zelda: Tears of the Kingdom (Switch) | 1.4.3 (update v720896) | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 (default), or nxnative | New in Hermit, **not built here yet**: MacNativeGames reports it runs well on Apple silicon. Built with your own `prod.keys`. | [games/the-legend-of-zelda-tears-of-the-kingdom](games/the-legend-of-zelda-tears-of-the-kingdom) |
| The Legend of Zelda: Breath of the Wild (Switch) | 1.9.0 (update v1114112) | [MacNativeGames](https://github.com/ly05010419/MacNativeGames) (default), or nxnative | New in Hermit, **not built here yet**. Built with your own `prod.keys`. | [games/the-legend-of-zelda-breath-of-the-wild](games/the-legend-of-zelda-breath-of-the-wild) |
| Every other Switch game nxnative has a profile for (133 more) | its profile's versions | nxnative | Added from nxnative's profiles and kept up to date automatically (checked daily): each page links nxnative's notes on how far it plays. A game with no profile can still be tried with an untested build, guessed from its files. | [games/](games) |
| PRAGMATA | update v196608 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/ccd834e06a3938834bb5579e2ccc6a0ad13d3970/dm/games/0400C76024710000). | [games/pragmata](games/pragmata) |
| Nintendo Switch Sports Resort | update v65536 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/f4b7e77c907b652097849c08fd8a5da07f99d17f/dm/games/04008E001F098000). | [games/nintendo-switch-sports-resort](games/nintendo-switch-sports-resort) |
| Sonic Frontiers Definitive Edition | update v65536 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/647f46f5b7c989355c2a2cad5dd5af672df04816/dm/games/0400921025B32000). | [games/sonic-frontiers-definitive-edition](games/sonic-frontiers-definitive-edition) |
| Resident Evil 4 | update v131072 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/11825d2a650316ab29ea7a4c31f921e03eec5b63/dm/games/0400569027BF4000). | [games/resident-evil-4](games/resident-evil-4) |
| Orbitals | update v327680 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/f7096458da98adcae46dc1a4b5e9c9ca07d778b9/dm/games/040032B023CA4000). | [games/orbitals](games/orbitals) |
| Fast Fusion | update v262144 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/b16693b3dcc2c92129f4d497637d4d4c9763384f/dm/games/040041E0212AE000). | [games/fast-fusion](games/fast-fusion) |
| Nintendo Switch 2 Welcome Tour | update v262144 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8d62601f375fa8e15bb6d5948b416f63959a0a4d/dm/games/040057C02159A000). | [games/nintendo-switch-2-welcome-tour](games/nintendo-switch-2-welcome-tour) |
| Super Mario Bros. Wonder – Nintendo Switch 2 Edition + Meetup in Bellabel Park | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/f35ebba74c8267f54b22a8b4c438047eb77ed1ae/dm/games/040015100B514001). | [games/super-mario-bros-wonder-nintendo-switch-2-edition-meetup-in-bellabel-park](games/super-mario-bros-wonder-nintendo-switch-2-edition-meetup-in-bellabel-park) |
| Xenoblade Chronicles 2 – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/67495b458f15222589b4e957eafb99cc08de2b1e/dm/games/0400E95004038001). | [games/xenoblade-chronicles-2-nintendo-switch-2-edition](games/xenoblade-chronicles-2-nintendo-switch-2-edition) |
| Xenoblade Chronicles X: Definitive Edition – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/0834cb6aebd151b6f153f8d6c12e11704e8ff951/dm/games/0400453019AA8001). | [games/xenoblade-chronicles-x-definitive-edition-nintendo-switch-2-edition](games/xenoblade-chronicles-x-definitive-edition-nintendo-switch-2-edition) |
| Xenoblade Chronicles: Definitive Edition – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/2b5b41f8225559734f4ac84133ab83da21a9249f/dm/games/0400FF500E34A001). | [games/xenoblade-chronicles-definitive-edition-nintendo-switch-2-edition](games/xenoblade-chronicles-definitive-edition-nintendo-switch-2-edition) |
| Cyberpunk 2077 | update v262144 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5a6b46e9d00f98ceb5d3942ea901bccc492c16e5/dm/games/0400DDB020648000). MacNativeGames also has a very early port (`games/cp77`, from a `.nup` only, not built through Hermit yet). | [games/cyberpunk-2077](games/cyberpunk-2077) |
| Kirby and the Forgotten Land – Nintendo Switch 2 Edition + Star-Crossed World | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/b5ef57be5446bc5f86b3a1509f0a44cdd2ee47a3/dm/games/04004D300C5AE001). | [games/kirby-and-the-forgotten-land-nintendo-switch-2-edition-star-crossed-world](games/kirby-and-the-forgotten-land-nintendo-switch-2-edition-star-crossed-world) |
| Red Dead Redemption: Nintendo Switch 2 Edition | update v458752 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/db1f0560dc1235d10021fa24597386d5966591db/dm/games/040000B0196AA000). | [games/red-dead-redemption-nintendo-switch-2-edition](games/red-dead-redemption-nintendo-switch-2-edition) |
| The Witcher 3: Wild Hunt — Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5e76f31a9b7418c1f7b80ce94f94a902a2274386/dm/games/040012F028BC2000). | [games/the-witcher-3-wild-hunt-nintendo-switch-2-edition](games/the-witcher-3-wild-hunt-nintendo-switch-2-edition) |
| The Legend of Zelda: Tears of the Kingdom – Nintendo Switch 2 Edition | 1.4.3 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/c6523f33573efcf15242bf0400f1e42dbceea9be/dm/games/0400F2C0115B6001). MacNativeGames also has an early port (`games/totk2`, from a `.nup` only, not built through Hermit yet). | [games/the-legend-of-zelda-tears-of-the-kingdom-nintendo-switch-2-edition](games/the-legend-of-zelda-tears-of-the-kingdom-nintendo-switch-2-edition) |
| ELDEN RING Tarnished Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/7f791a84152a8d3b24e232e5848d37cc98d57d82/dm/games/0400F5802371E000). | [games/elden-ring-tarnished-edition](games/elden-ring-tarnished-edition) |
| Xenoblade Chronicles 3 – Nintendo Switch 2 Edition | update v786432 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/c1ee242c04ac5b1a2604bad9bf6acabf6b7596e6/dm/games/040074F013262001). | [games/xenoblade-chronicles-3-nintendo-switch-2-edition](games/xenoblade-chronicles-3-nintendo-switch-2-edition) |
| Resident Evil 7 Biohazard Gold Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8efc673d2780acf204184156661285a1b1cd9e37/dm/games/0400101024F7A000). | [games/resident-evil-7-biohazard-gold-edition](games/resident-evil-7-biohazard-gold-edition) |
| Devil May Cry 5 | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/fbc16fb603f674dd4862d405aa13fe5a8f3db07a/dm/games/0400CA902660C000). | [games/devil-may-cry-5](games/devil-may-cry-5) |
| Hollow Knight: Silksong – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/c9b656d46cbd4b709b0fd835e46f067afbec692f/dm/games/040013C00E930000). | [games/hollow-knight-silksong-nintendo-switch-2-edition](games/hollow-knight-silksong-nintendo-switch-2-edition) |
| Hogwarts Legacy | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/0b88bef31c8edbbae0d2e35a4b2c86e3f0da9b10/dm/games/04009570209F8000). | [games/hogwarts-legacy](games/hogwarts-legacy) |
| Kunitsu-Gami: Path of the Goddess | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5fd5bffad9df349a58bf63f6911e5e2aa416e899/dm/games/04000470212CE000). | [games/kunitsu-gami-path-of-the-goddess](games/kunitsu-gami-path-of-the-goddess) |
| Stellar Blade Complete Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5fd5bffad9df349a58bf63f6911e5e2aa416e899/dm/games/0400341027E14000). | [games/stellar-blade-complete-edition](games/stellar-blade-complete-edition) |
| The Elder Scrolls V: Skyrim Anniversary Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/2ee675e7e6ac133cb37439c16519cc9c7421b4d4/dm/games/04008C6024BB4000). | [games/the-elder-scrolls-v-skyrim-anniversary-edition](games/the-elder-scrolls-v-skyrim-anniversary-edition) |
| Persona 3 Reload | update v262144 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/f8a045a7fd8b44a8a252869b19ef37a879891a3f/dm/games/040091C0232EE000). | [games/persona-3-reload](games/persona-3-reload) |
| Resident Evil Requiem | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/b005d99b8ebf2ae1bbac2a8a75d7352ef1ac6d0a/dm/games/0400A58024718000). | [games/resident-evil-requiem](games/resident-evil-requiem) |
| eFootball Kick-Off! | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/799c0493fa9e121e1f00eb05512afb37a69f94c2/dm/games/0400984020BE8000). | [games/efootball-kick-off](games/efootball-kick-off) |
| The Legend of Zelda: Breath of the Wild – Nintendo Switch 2 Edition | 1.9.0 | [nxnative](https://github.com/seedds/nxnative) (default), or [MacNativeGames](https://github.com/ly05010419/MacNativeGames) by ly05010419 | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/00248bb2e34e6ea86896f659bf71c1b22eace0b0/dm/games/04007EF00011E001). MacNativeGames also has an early port (`games/botw2`, from a `.nup` only, not built through Hermit yet). | [games/the-legend-of-zelda-breath-of-the-wild-nintendo-switch-2-edition](games/the-legend-of-zelda-breath-of-the-wild-nintendo-switch-2-edition) |
| Pokémon Legends: Z-A – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/aa2f6ea9575a185597e28d789fad936485c46fc2/dm/games/0400F43008C44001). | [games/pokemon-legends-z-a-nintendo-switch-2-edition](games/pokemon-legends-z-a-nintendo-switch-2-edition) |
| DELTARUNE | update v655360 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/43ff3b7906a5ae50da814c356bb4013a167a0115/dm/games/0400303021AAC000). | [games/deltarune](games/deltarune) |
| The Adventures of Elliot: The Millennium Tales | update v196608 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/eb51f380a50928705bdd0fef8fb68dc26483f53f/dm/games/0400B6302227E000). | [games/the-adventures-of-elliot-the-millennium-tales](games/the-adventures-of-elliot-the-millennium-tales) |
| Pokémon Scarlet – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/a7963b2c4109e9018d3bce85bf5efb975af74cd6/dm/games/0400A3D008C5C000). | [games/pokemon-scarlet-nintendo-switch-2-edition](games/pokemon-scarlet-nintendo-switch-2-edition) |
| Mario Kart 8 Deluxe | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/2f4fb43ecbaa1fa66cc55a3f481be9c4465653ac/dm/games/0400152000022000). | [games/mario-kart-8-deluxe](games/mario-kart-8-deluxe) |
| The Elder Scrolls IV: Oblivion Remastered | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/37002f90a43a5579b19d2b4a8a861b3d685b059f/dm/games/0400A71024D16000). | [games/the-elder-scrolls-iv-oblivion-remastered](games/the-elder-scrolls-iv-oblivion-remastered) |
| Animal Crossing: New Horizons – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/0a87362eadfee18972642c7327cbf4f74ff70188/dm/games/04006F8002326000). | [games/animal-crossing-new-horizons-nintendo-switch-2-edition](games/animal-crossing-new-horizons-nintendo-switch-2-edition) |
| Bravely Default Flying Fairy HD Remaster | update v131072 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/2d0ac6807d3f1523a70c1e28cfff14fc4b8f961e/dm/games/0400DC401FCE6000). | [games/bravely-default-flying-fairy-hd-remaster](games/bravely-default-flying-fairy-hd-remaster) |
| Pikmin 4 – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/b46c4e43e6deedd1718552148e7ef5a02d69fac1/dm/games/0400B7C00933A000). | [games/pikmin-4-nintendo-switch-2-edition](games/pikmin-4-nintendo-switch-2-edition) |
| FINAL FANTASY VII REMAKE INTERGRADE | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/c0c465fae981cc9b35f61e4042525d8ab8767568/dm/games/040093D0233B0000). | [games/final-fantasy-vii-remake-intergrade](games/final-fantasy-vii-remake-intergrade) |
| Metroid Prime 4: Beyond – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5df5cca1d51d634dd8be5a516647f54d13fefa12/dm/games/040019A01E2F2001). | [games/metroid-prime-4-beyond-nintendo-switch-2-edition](games/metroid-prime-4-beyond-nintendo-switch-2-edition) |
| Super Mario Party Jamboree – Nintendo Switch 2 Edition + Jamboree TV | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/77c6b875b1cc80837d0b0037dfac2903ef96f58a/dm/games/0400965017338001). | [games/super-mario-party-jamboree-nintendo-switch-2-edition-jamboree-tv](games/super-mario-party-jamboree-nintendo-switch-2-edition-jamboree-tv) |
| Super Mario Odyssey | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/60a56b00afddb9098faec1ad28de9cc1b7e8df90/dm/games/0400000000010000). | [games/super-mario-odyssey](games/super-mario-odyssey) |
| FINAL FANTASY VII REBIRTH | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/4fc1a4fbdcfde62f261b4e54f625b3fd82c5a0e1/dm/games/04008BE0262BC000). | [games/final-fantasy-vii-rebirth](games/final-fantasy-vii-rebirth) |
| HITMAN World of Assassination | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/2673fc001252a4101200d92ff43429a65f71db8e/dm/games/04006CC0223D2000). | [games/hitman-world-of-assassination](games/hitman-world-of-assassination) |
| Yakuza 0 Director's Cut | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/25f56896d79add1e644fa992f1f85a03074daec4/dm/games/0400BBB020FF0000). | [games/yakuza-0-director-s-cut](games/yakuza-0-director-s-cut) |
| EA SPORTS FC 26 | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/a54b63a09e02731bd120115b9738530580058aca/dm/games/0400C460219B2000). | [games/ea-sports-fc-26](games/ea-sports-fc-26) |
| Mina the Hollower – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/128bddda7b64bb9e88158fab85c38a6d6e1fcd67/dm/games/0400DCD01F306000). | [games/mina-the-hollower-nintendo-switch-2-edition](games/mina-the-hollower-nintendo-switch-2-edition) |
| Harvest Moon: Echoes of Teradea – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/c19c4c99e3af094cfc6590fbda0a4e0523e77260/dm/games/0400839022642001). | [games/harvest-moon-echoes-of-teradea-nintendo-switch-2-edition](games/harvest-moon-echoes-of-teradea-nintendo-switch-2-edition) |
| Overcooked! 2 – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/d217d469352e12c59b225ea08be421c1c8811bd5/dm/games/04006FD0080B2001). | [games/overcooked-2-nintendo-switch-2-edition](games/overcooked-2-nintendo-switch-2-edition) |
| Lies of P: Complete Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/531bdddcdfa012321411962da3c52cf8cbd2177a/dm/games/0400F0E024D46000). | [games/lies-of-p-complete-edition](games/lies-of-p-complete-edition) |
| Mewgenics | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/bab348ebc8f0e80e18f40ce79bcb40970fd7211b/dm/games/04009B802881A000). | [games/mewgenics](games/mewgenics) |
| Resident Evil Village Gold Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/08b12aeabf9e18f992389c75a0f1e16747ffd1a6/dm/games/0400B78024F7E000). | [games/resident-evil-village-gold-edition](games/resident-evil-village-gold-edition) |
| Hades II – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5d83b0da8020ba7d18ead19ce5b0d01eca757e3f/dm/games/0400A00019DE0000). | [games/hades-ii-nintendo-switch-2-edition](games/hades-ii-nintendo-switch-2-edition) |
| MONSTER HUNTER STORIES 3: TWISTED REFLECTION | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/71280998cb36476b2007b9e90e8c72d3c0b55e28/dm/games/0400D1E0237CC000). | [games/monster-hunter-stories-3-twisted-reflection](games/monster-hunter-stories-3-twisted-reflection) |
| Star Wars Outlaws | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/6374effa886553a3204e6f30cf8f0060540c2e11/dm/games/0400FED0215A4000). | [games/star-wars-outlaws](games/star-wars-outlaws) |
| Super Mario Galaxy 2 – Nintendo Switch 2 Edition | update v393216 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/dbb40bafa4a7de40a124315772aa91ddd0ce0804/dm/games/0400FD8022DAA000). | [games/super-mario-galaxy-2-nintendo-switch-2-edition](games/super-mario-galaxy-2-nintendo-switch-2-edition) |
| Assassin's Creed Shadows | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/197055037688886d5ca3573a491eba296774f22c/dm/games/04008150213A2000). | [games/assassin-s-creed-shadows](games/assassin-s-creed-shadows) |
| FATAL FRAME II: Crimson Butterfly REMAKE | update v524288 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/bab514f137a129b421bb66d6ae2583728c7e8028/dm/games/04005550254B8000). | [games/fatal-frame-ii-crimson-butterfly-remake](games/fatal-frame-ii-crimson-butterfly-remake) |
| Back to the Dawn | update v524288 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/6a17448743fbdac36297cd3f3c8eb43f6e0027d2/dm/games/040055202608A000). | [games/back-to-the-dawn](games/back-to-the-dawn) |
| MOUSE: P.I. For Hire | update v458752 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/ccf81249133fc3bc723234c73aa70e7f92dabe14/dm/games/040094B02455C000). | [games/mouse-p-i-for-hire](games/mouse-p-i-for-hire) |
| Minecraft: Nintendo Switch 2 Edition | update v262144 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/18716a722514d73fe3133a7605ecd31d9caac2c8/dm/games/04008A90274EC000). | [games/minecraft-nintendo-switch-2-edition](games/minecraft-nintendo-switch-2-edition) |
| Cronos: The New Dawn | update v655360 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/3721b61cc5e81a37020887c13b3457fe6bd73d13/dm/games/040023502410A000). | [games/cronos-the-new-dawn](games/cronos-the-new-dawn) |
| Fallout 4 Anniversary Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8968ed932439a70ef725fa3107edbed2f9e83c8f/dm/games/0400B7A02454A000). | [games/fallout-4-anniversary-edition](games/fallout-4-anniversary-edition) |
| Starsand Island | update v524288 | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/1ba89449b8696f6893ae1d66ef5fe28d844ef46e/dm/games/0400C3F0272EE000). | [games/starsand-island](games/starsand-island) |
| RAIDOU Remastered: The Mystery of the Soulless Army | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/ea11b38560a8d521f7a4345937d7508329c8cf86/dm/games/04003FB022F4E000). | [games/raidou-remastered-the-mystery-of-the-soulless-army](games/raidou-remastered-the-mystery-of-the-soulless-army) |
| DAVE THE DIVER – Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/aaeb58f386bfecbce244e4527b87f1934b2be948/dm/games/040097F018538001). | [games/dave-the-diver-nintendo-switch-2-edition](games/dave-the-diver-nintendo-switch-2-edition) |
| Yakuza Kiwami | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/f626a0194fadca5cdfb6ea4fe188103d5a5466a0/dm/games/0400F65024266000). | [games/yakuza-kiwami](games/yakuza-kiwami) |
| DYNASTY WARRIORS: ORIGINS | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/e32a81080ff1bae62520850c5a94bc4f2e749af4/dm/games/0400617024E42000). | [games/dynasty-warriors-origins](games/dynasty-warriors-origins) |
| High On Life 2 | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8de324f5f62708f2dd28e5a51c07d71f27f79de3/dm/games/0400410024C4E000). | [games/high-on-life-2](games/high-on-life-2) |
| Sonic Racing: CrossWorlds Nintendo Switch 2 Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/44edf0918be71d76ea343a599e543c3aab8faf19/dm/games/04006E001823C001). | [games/sonic-racing-crossworlds-nintendo-switch-2-edition](games/sonic-racing-crossworlds-nintendo-switch-2-edition) |
| EA SPORTS FC 27 | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/39e586258b6aa7f2573ac364c9adedd98d877376/dm/games/0400CE0025D42000). | [games/ea-sports-fc-27](games/ea-sports-fc-27) |
| Wo Long Fallen Dynasty Complete Edition | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/194ac8bac631b218eceb89cde77e1185e6528fed/dm/games/04009360204A8000). | [games/wo-long-fallen-dynasty-complete-edition](games/wo-long-fallen-dynasty-complete-edition) |
| Super Meat Boy 3D | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/cd3a71114d026c57cd03ebe85da3697d2bb8ced9/dm/games/040062C02722A000). | [games/super-meat-boy-3d](games/super-meat-boy-3d) |
| SnowRunner | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/a868b5c00f432d66db88b42b37d9793faaccabe2/dm/games/0400B3E026C64000). | [games/snowrunner](games/snowrunner) |
| STREET FIGHTER 6 | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/76392a5ea13bcd80813262b48e6d4ed98b1089b3/dm/games/040078001CCF6000). | [games/street-fighter-6](games/street-fighter-6) |
| Dragon’s Dogma 2: Dark Arisen | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/8edcc369289f0f4913c49a415d3f530a30ac7b30/dm/games/0400BB80271AE000). | [games/dragons-dogma-2-dark-arisen](games/dragons-dogma-2-dark-arisen) |
| Indiana Jones and the Great Circle | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/fa2218a061383f2a91f9e2fb08cf26037baa2f1d/dm/games/0400C11023B5A000). | [games/indiana-jones-and-the-great-circle](games/indiana-jones-and-the-great-circle) |
| BRIGANDINE ABYSS | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/d32d3d7ed81b0d2671b79ea9f124d89feb17ddbb/dm/games/040010002804A000). | [games/brigandine-abyss](games/brigandine-abyss) |
| HOT WHEELS INFINITE RUSH | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/76d0dcd35a41eccef1cfee07b36dee9e7d7634fe/dm/games/0400DBB02626E000). | [games/hot-wheels-infinite-rush](games/hot-wheels-infinite-rush) |
| SHINOBI: Art of Vengeance | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/5c1dd516e0213091c58e66d4e06ca7aac7c76e20/dm/games/04008D30269A4000). | [games/shinobi-art-of-vengeance](games/shinobi-art-of-vengeance) |
| TRUXTON EXTREME | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/0705ae2b9051044425016c2dd8d9add52f50e838/dm/games/0400E5502720C000). | [games/truxton-extreme](games/truxton-extreme) |
| Clive Barker's Hellraiser: Revival | base game | [nxnative](https://github.com/seedds/nxnative) | Added from nxnative's profile: see [its notes](https://github.com/seedds/nxnative/tree/e8d3185bf0085e1b65a535322b05bbba81406c66/dm/games/04001A3028890000). | [games/clive-barker-s-hellraiser-revival](games/clive-barker-s-hellraiser-revival) |
| Your game? | | | | [docs/porting.md](docs/porting.md) |

> **Mario Kart World on a 16 GB Mac:** Macs with less than 24 GB now get nxnative's build of Mario Kart World automatically, which needs much less memory (about 11 GB): players report 60 fps on a 16 GB M6 and 36-40 fps on a 16 GB M1 Pro. azmasm's build can grow past 20 GB in long sessions, so it is kept for Macs with 24 GB or more ([both builds](games/mario-kart-world/README.md#two-builds)).

### Your dump folder

The files your dump tool wrote, for example:

| Game | The folder you choose holds |
|---|---|
| Mario Kart World 1.0.0 | `exefs/` and `romfs/` (or `base/exefs` and `base/romfs`) |
| Donkey Kong Bananza | `base/` and `updates/458752/` (and `dlc/`, if you have it) |
| Pokémon Pokopia | `base/exefs` and `updates/<version>/` |
| Yoshi and the Mysterious Book | `base/` and `updates/131072/` |
| Splatoon Raiders | `base/` and `updates/65536/` |
| Hyrule Warriors: Age of Imprisonment | `base/` and `updates/196608/` |
| Fire Emblem Fortune's Weave | `exefs/` and `romfs/` |
| Mario Tennis Fever | `base/` and `updates/327680/` |
| Star Fox | `base/` and `updates/131072/` |
| Kirby Air Riders | `base/` and `updates/458752/` |
| The Legend of Zelda: Ocarina of Time | `base/` and `updates/131072/` |
| PRAGMATA | `base/` and `updates/196608/` |
| Nintendo Switch Sports Resort | `base/` and `updates/65536/` |
| Sonic Frontiers Definitive Edition | `base/` and `updates/65536/` |
| Resident Evil 4 | `base/` and `updates/131072/` |
| Orbitals | `base/` and `updates/327680/` |
| Fast Fusion | `base/` and `updates/262144/` |
| Nintendo Switch 2 Welcome Tour | `base/` and `updates/262144/` |
| Super Mario Bros. Wonder – Nintendo Switch 2 Edition + Meetup in Bellabel Park | `base/` (exefs and romfs) |
| Xenoblade Chronicles 2 – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Xenoblade Chronicles X: Definitive Edition – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Xenoblade Chronicles: Definitive Edition – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Cyberpunk 2077 | `base/` and `updates/262144/` |
| Kirby and the Forgotten Land – Nintendo Switch 2 Edition + Star-Crossed World | `base/` (exefs and romfs) |
| Red Dead Redemption: Nintendo Switch 2 Edition | `base/` and `updates/458752/` |
| The Witcher 3: Wild Hunt — Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| The Legend of Zelda: Tears of the Kingdom – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| ELDEN RING Tarnished Edition | `base/` (exefs and romfs) |
| Xenoblade Chronicles 3 – Nintendo Switch 2 Edition | `base/` and `updates/786432/` |
| Resident Evil 7 Biohazard Gold Edition | `base/` (exefs and romfs) |
| Devil May Cry 5 | `base/` (exefs and romfs) |
| Hollow Knight: Silksong – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Hogwarts Legacy | `base/` (exefs and romfs) |
| Kunitsu-Gami: Path of the Goddess | `base/` (exefs and romfs) |
| Stellar Blade Complete Edition | `base/` (exefs and romfs) |
| The Elder Scrolls V: Skyrim Anniversary Edition | `base/` (exefs and romfs) |
| Persona 3 Reload | `base/` and `updates/262144/` |
| Resident Evil Requiem | `base/` (exefs and romfs) |
| eFootball Kick-Off! | `base/` (exefs and romfs) |
| The Legend of Zelda: Breath of the Wild – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Pokémon Legends: Z-A – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| DELTARUNE | `base/` and `updates/655360/` |
| The Adventures of Elliot: The Millennium Tales | `base/` and `updates/196608/` |
| Pokémon Scarlet – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Mario Kart 8 Deluxe | `base/` (exefs and romfs) |
| The Elder Scrolls IV: Oblivion Remastered | `base/` (exefs and romfs) |
| Animal Crossing: New Horizons – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Bravely Default Flying Fairy HD Remaster | `base/` and `updates/131072/` |
| Pikmin 4 – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| FINAL FANTASY VII REMAKE INTERGRADE | `base/` (exefs and romfs) |
| Metroid Prime 4: Beyond – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Super Mario Party Jamboree – Nintendo Switch 2 Edition + Jamboree TV | `base/` (exefs and romfs) |
| Super Mario Odyssey | `base/` (exefs and romfs) |
| FINAL FANTASY VII REBIRTH | `base/` (exefs and romfs) |
| HITMAN World of Assassination | `base/` (exefs and romfs) |
| Yakuza 0 Director's Cut | `base/` (exefs and romfs) |
| EA SPORTS FC 26 | `base/` (exefs and romfs) |
| Mina the Hollower – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Harvest Moon: Echoes of Teradea – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Overcooked! 2 – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Lies of P: Complete Edition | `base/` (exefs and romfs) |
| Mewgenics | `base/` (exefs and romfs) |
| Resident Evil Village Gold Edition | `base/` (exefs and romfs) |
| Hades II – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| MONSTER HUNTER STORIES 3: TWISTED REFLECTION | `base/` (exefs and romfs) |
| Star Wars Outlaws | `base/` (exefs and romfs) |
| Super Mario Galaxy 2 – Nintendo Switch 2 Edition | `base/` and `updates/393216/` |
| Assassin's Creed Shadows | `base/` (exefs and romfs) |
| FATAL FRAME II: Crimson Butterfly REMAKE | `base/` and `updates/524288/` |
| Back to the Dawn | `base/` and `updates/524288/` |
| MOUSE: P.I. For Hire | `base/` and `updates/458752/` |
| Minecraft: Nintendo Switch 2 Edition | `base/` and `updates/262144/` |
| Cronos: The New Dawn | `base/` and `updates/655360/` |
| Fallout 4 Anniversary Edition | `base/` (exefs and romfs) |
| Starsand Island | `base/` and `updates/524288/` |
| RAIDOU Remastered: The Mystery of the Soulless Army | `base/` (exefs and romfs) |
| DAVE THE DIVER – Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| Yakuza Kiwami | `base/` (exefs and romfs) |
| DYNASTY WARRIORS: ORIGINS | `base/` (exefs and romfs) |
| High On Life 2 | `base/` (exefs and romfs) |
| Sonic Racing: CrossWorlds Nintendo Switch 2 Edition | `base/` (exefs and romfs) |
| EA SPORTS FC 27 | `base/` (exefs and romfs) |
| Wo Long Fallen Dynasty Complete Edition | `base/` (exefs and romfs) |
| Super Meat Boy 3D | `base/` (exefs and romfs) |
| SnowRunner | `base/` (exefs and romfs) |
| STREET FIGHTER 6 | `base/` (exefs and romfs) |
| Dragon’s Dogma 2: Dark Arisen | `base/` (exefs and romfs) |
| Indiana Jones and the Great Circle | `base/` (exefs and romfs) |
| BRIGANDINE ABYSS | `base/` (exefs and romfs) |
| HOT WHEELS INFINITE RUSH | `base/` (exefs and romfs) |
| SHINOBI: Art of Vengeance | `base/` (exefs and romfs) |
| TRUXTON EXTREME | `base/` (exefs and romfs) |
| Clive Barker's Hellraiser: Revival | `base/` (exefs and romfs) |

**A `.nup` file works too** (a NUP container: the base game, updates and DLC in one file, no keys needed): choose the file itself, or a folder holding it. Every build that runs on nxnative's builder opens it directly; azmasm's build of Mario Kart World (`switch2mac` on the command line) needs a dump folder, so the app recommends another build for a `.nup`.

**Switch games:** choose the game's `.nsp` or `.xci` file, or the folder with its base game, update and DLC, then your own `prod.keys` when the app asks. The app recognises the game from the file names dump tools write (`Game [0100F2C0115B6000][v0].nsp`); nxnative's builder opens the files. Tested builds for Switch 1 games, and more of them, are coming.

Copied off your console over FTP? Use **binary** transfer mode, or the files get damaged. A damaged dump is named in the app before you build.

## What you get

`<Game>.app`: a normal, double-clickable Mac app that carries everything it needs (it keeps working after you delete the build folder). Every game's app works the same way:

- Opens straight into the game, windowed or full screen (no settings window first).
- **Key 1**: the performance overlay (top right). Compact (FPS + resolution) → detailed (30-second FPS graph, GPU time, frame time, CPU, memory, the game's frame pacing) → off.
- **Key 2**: the settings panel (Esc closes it): the game's settings, the overlay and full screen change at once, the rest at the next launch.
- Controllers (Xbox, PlayStation, Switch Pro and others macOS recognises) and the keyboard.
- Saves in `~/Library/Application Support/nxnative/<title ID>/save`, the log in `~/Library/Logs/nxnative/<title ID>.log`.

## Without the app: Terminal

The app runs the same script as these commands; they are the same for every game, and `build` reads which game the dump is. You also need **Python 3.12 or newer** and **git** (which comes with Xcode's command line tools).

```bash
git clone https://github.com/azmasm/hermit.git
```

```bash
cd hermit
```

```bash
./hermit.py setup
```

```bash
./hermit.py build "/path/to/your/dump"
```

```bash
./hermit.py install
```

- `setup` checks macOS, Xcode, Metal, .NET, Python and git, and stops with the exact fix for anything missing; then it makes a Python environment in `.venv` (it finds a new enough Python by itself: macOS's own is too old).
- `build` writes only into `./work`. Mario Kart World is built step by step here ([its page](games/mario-kart-world/README.md#build)). The other games: their engine is fetched once into `./engines` at the version the game's `game.json` names, Hermit's front end (overlay and key-2 settings) is added to it, and the engine's own builder makes the app.
- `build` first checks there is enough free disk space for that game.
- `install` moves the app to `/Applications`, replacing an older one, then removes the build files the app no longer needs (the game unpacked, temporary files, the build's engine download: often tens of GB). The shader caches stay, so a rebuild is still quick. `HERMIT_KEEP_BUILD=1` keeps everything (for `run` and `refresh`).
- `./hermit.py builds <game>` shows a game's builds, the one your Mac gets and why, and how each ran on players' Macs; `build --engine <id>` builds another one.

### The first start waits

After every install macOS scans the new app (tens of GB) before it lets it run: **1-3 minutes with no window and no Dock icon**. Wait; do not open it a second time. Later starts are immediate.

## Controls

Controllers map by position (right button = A, bottom = B, top = X, left = Y; Nintendo pads by label). Keyboard: WASD left stick, arrow keys D-pad, J K U I = A B X Y, Q E = L R, Z C = ZL ZR, Return = +, Tab = −, F / G stick presses, 1 overlay, 2 settings, ⌃⌘F full screen, ⌘Q quit. The mouse is the touchscreen.

## Problems

| What you see | What to do |
|---|---|
| "Apple could not verify Hermit-….pkg" (or a game) | **System Settings → Privacy & Security** → scroll down → **Open Anyway**. Only needed the first time. |
| "Hermit is damaged and can't be opened" | You opened the zip instead of the installer: delete that copy and use `Hermit-<version>.pkg` from Releases. |
| The app's setup says something is missing | Install what it names (Xcode, its Metal Toolchain, .NET 10), then open the app again. |
| "not enough free disk space" | Free up the space it names (empty the Trash too), then try again. |
| "cut short or damaged", or the build stops while reading the game's files | The dump was damaged while copying. Copy it off the console again in **binary** mode, and check the folder is the right one ([Your dump folder](#your-dump-folder)). |
| "title ... is not supported yet" or "not a version this profile knows" | That folder is another game, or another version than the one listed above. |
| The game doesn't open after installing | The first start waits 1-3 minutes with no window. Wait; don't open it twice. |
| It stutters in a new place | It is building something for the first time; it is smooth after. When you close the game it may offer to **Send** what it built, so others don't stutter there (see Contributing). |

Still stuck? Open an issue on this page with a screenshot and the game's log: in Finder, **Go → Go to Folder…** and paste `~/Library/Logs/nxnative`, then attach the `.log` file named after your game's title ID (Mario Kart World `0400C3F00006E000`, Donkey Kong Bananza `040074A01BF12000`, Pokémon Pokopia `0400A3A01EE4C000`). Never attach game files, the app or saves. Each game's own known issues are on its page.

## How it works

The runtime loads the game's modules into memory, rewrites their system calls and SDK functions into calls to native code (file system, audio, input, threads, time), and implements NVN2, the Switch 2 graphics API, on Metal. Switch 2 shaders (NVIDIA Ampere code) are translated into Metal Shading Language ahead of time and compiled into Metal libraries.

Each game is built with the engine its port was made with, pinned in its `game.json`: azmasm's build ([hermit-builds](https://github.com/azmasm/hermit-builds), a fork of nxnative) for Mario Kart World, upstream [nxnative](https://github.com/seedds/nxnative) for most games, and xFractals' [pokopia-native](https://github.com/azmasm/pokopia-native) (a preserved copy) for Pokopia. Some games also use a port's own fork or [MacNativeGames](https://github.com/ly05010419/MacNativeGames). Hermit adds the same front end to every one but MacNativeGames' builds (overlay, settings, the shared shader list), and when a game has more than one build it picks the one that suits your Mac from players' reports. A check about every 5 minutes looks for new engine versions and moves a game to one once its checks pass. The story of getting Mario Kart World from a black screen to 58 fps on Hermit's engine: [docs/mario-kart-world.md](docs/mario-kart-world.md).

## Repository layout

| Path | What |
|---|---|
| `hermit.py` | what the app runs: setup, identify, build, install (and run, refresh, builds for developers) |
| `games/<game>/` | one folder per game: `game.json` (title ID, name, version; the engine and its commit for a game built with another engine, or several builds and which Mac gets which, as for Mario Kart World), its page (`README.md`: dump, build, settings, known issues) and, for Mario Kart World, the app's settings (`launcher.py`, `env.txt`) and the run-time shader list (`runtime_shaders.tsv`) |
| `games/<game>/shader_list.tsv` | that game's shared shader list (see Contributing): one per game and build, for the engine its app is built with (a second build's: `shader_list-<build>.tsv`) |
| `app/` | the Hermit app (SwiftPM; `app/tools/make_app.sh` makes `app/build/Hermit.app`, `--bundle-tools` the download with Python and tools inside), adapted from [NX2Apple](https://github.com/LNPANDY/NX2Apple) (MIT) |
| `tools/shader_list.py` | the shared shader lists: stats, merge, collect the lists players send, ship each build's list |
| `tools/reports.py` | players' How it ran reports: reads a report issue into the game's `reports.tsv` |
| `tools/nup.py` | reads a `.nup` dump (which game, which versions) before anything is built |
| `tools/issue_guard.py` | hides issues and comments that contain keys, game files or links to sites that hand them out ([LEGAL.md](LEGAL.md)) |
| `tools/engine/` | Hermit's front end for the games built with another engine: the overlay and settings panel (`s2m_ui.m`), the script that adds it to that engine (`patch.py`) and the one that moves those games to their build's newest commit (`update.py`) |
| `tools/engine/lan/` | Mario Kart World LAN local-play, Eglantine room compatibility, virtual sockets, online authorization and their tests; rebuild/deploy steps: [docs/mario-kart-world-lan-rebuild-runbook.md](docs/mario-kart-world-lan-rebuild-runbook.md) |
| `tools/porting/` | helpers for bringing up a game: run-time shader finder, NSO disassembly helper, pass tracer, performance summary |
| `docs/` | [porting.md](docs/porting.md) (bringing up a game), [mario-kart-world.md](docs/mario-kart-world.md) (how the first port was made), [mario-kart-world-lan-rebuild-runbook.md](docs/mario-kart-world-lan-rebuild-runbook.md) (LAN rebuild/release), [splatoon-raiders-mods.md](docs/splatoon-raiders-mods.md) (the Raiders host-side mods) |
| `.github/` | the issue forms (How it ran, Shader list, Problem) and the workflows that read them, guard them and keep the builds up to date |
| `LEGAL.md`, `NOTICE.md`, `LICENSE` | what Hermit does and does not do, every project it builds on, its MIT licence |
| `AGENTS.md` | notes for AI coding assistants |
| `CHANGELOG.md` | what changed, release by release |

Made by the build, never committed: `work/` (the build), `engines/` (each game's engine, fetched at the commit its `game.json` names), `.venv/`.

The engine of azmasm's build of Mario Kart World, a fork of nxnative with its Switch 2 work and the game's profile, is its own repository: [hermit-builds](https://github.com/azmasm/hermit-builds). Engine bugs and fixes (graphics, crashes, speed) go there; everything else here. Not sure? Open it here, and it is moved if it belongs there.

## Contributing

**Tell us how a game ran on your Mac.** Each game's reports table, and the build Hermit picks for each Mac, come from players' reports. Use the [How it ran](https://github.com/azmasm/hermit/issues/new?template=how-it-ran.yml) form: the game, your Mac (model, chip, memory), macOS, the frame rate and how far you played. Nothing about you is recorded. The form is read automatically: a maintainer checks the row it makes and adds it to the game's reports.

**No code needed: send your shaders and pipelines.** Every game has its own shared shader list, `games/<game>/shader_list.tsv`: the shaders and Metal pipelines players have met, which each build prepares before the first frame so new places don't stutter. A list belongs to one game and to the engine its app is built with (its first line says which), so rows never mix between games. It holds identifiers only: no game data.

You don't need to do anything while you play. The app keeps what it built that the list lacks in `~/Library/Application Support/nxnative/<title ID>/shader-list-contribution.txt`, and each time 100 new rows have built up it asks when you close the game:

- **Send** opens the **Shader list** form on GitHub and shows the one file to send in Finder (`shader-list-<title ID>-<date>.txt`): drag it into the form's file box and press **Create** (the form needs the file). If you close that Finder window, choose **Go > Go to Folder** in Finder and enter `~/Library/Application Support/nxnative/<title ID>`. The game never uploads anything by itself.
- Within a minute or two the list is checked and added to the game's shared list, and the issue is closed with a thank-you: everyone's next build of the game prepares those shaders. If something is wrong (another game, a build that is not named), a comment on the issue says so, and dragging a new file into a comment tries again: each file is read by itself. The thank-you comes only once the new rows are saved.
- **Remind me later** asks again after 100 more; **Stop reminding** never asks again.

### Is sending safe?

Yes. The file is **a list of shader IDs, not shaders**: like sending library book numbers instead of the books.

- Each line is a short code of letters and numbers, a fingerprint of a shader or of a render setup (which two shaders go together, colour formats, blending). Nobody can rebuild a shader, or anything of the game, from it.
- When another player's app reads the list, it finds those codes among the shaders built from **their own** copy of the game and prepares them early. Nothing of yours reaches them but the codes.
- It holds no game files, no shader code (the game's shaders the app saves in its `shdump` folder stay on your Mac), no saves, no file paths, and nothing about you or your Mac.
- The list only takes lines of that exact form: anything else in a file is thrown away.
- The game never uploads anything by itself: you see the file, you choose to send it, and it appears publicly on this repository under your GitHub account.

Each form is read by a GitHub workflow (`.github/workflows/shader-lists.yml`, running `./tools/shader_list.py collect --issue <n> --apply`): it checks each file belongs to that game and to one of its builds, and every shader it names to that build's shader map (when there is one), and commits the new rows to `main`; later builds carry them. Maintainers can have an issue read again from the Actions tab (**Shader lists > Run workflow**), or run `collect` by hand (`--apply --close`). `./tools/shader_list.py stats` shows each list. This works the way [MacNativeGames](https://github.com/ly05010419/MacNativeGames) shares Tears of the Kingdom's shader list, by ly05010419.

Other improvements are welcome too: speed-ups, fixes, testing on other Macs, game updates and new games. Open an issue with the log and screenshots, or a pull request. Give speed-ups an off switch and check that the picture is unchanged. Never attach game files, shader dumps, Metal libraries, saves or built apps.

## Licences and credits

MIT. The engines are separate repositories under their own licences ([hermit-builds](https://github.com/azmasm/hermit-builds): MIT, except its `nx2_lower` (GPL-3.0-or-later) and third-party code). Built on nxnative by seedds, the Switch 2 patch series by potentialad9091, Eglantine's shader lowering, Ryujinx's shader translator and xFractals' pokopia-native; the shared pipeline list and the overlay / settings panel design follow MacNativeGames by ly05010419. Details: [NOTICE.md](NOTICE.md), [LEGAL.md](LEGAL.md).
