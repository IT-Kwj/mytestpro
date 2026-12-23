# Notes for AI coding assistants

These notes are for an AI coding assistant (Claude Code, Codex, Cursor and others) helping someone work on Hermit: the app, a game's builds, or a new game. Read [README.md](README.md) first, then [docs/porting.md](docs/porting.md) for bring-up work.

## What this project is

Hermit is a Mac app (`app/`, released as `Hermit-<version>.pkg` for new installs and `Hermit-macOS-arm64.zip` for its own updater) that builds native Mac apps of Nintendo Switch and Switch 2 games from the user's own dump. Players use the app; the app runs `hermit.py` from its own copy of this repository, which it updates from `main` when it opens. So a change to `games/`, `hermit.py` or `tools/` reaches players with a push; a change to `app/` needs a new release. The game's Arm code runs natively; it is not an emulator.

Each game in `games/<game>/` is built with the engine its port was made with, pinned to a commit in its `game.json`, and fetched into `engines/<kind>-<commit>/` by `build`:

- **Hermit's own engine**, [hermit-builds](https://github.com/azmasm/hermit-builds) (a fork of [nxnative](https://github.com/seedds/nxnative) with NVN2 on Metal, mesh / task shaders, movies, translator fixes and performance work): Mario Kart World 1.0.0, built step by step by `hermit.py`.
- **upstream nxnative**: Donkey Kong Bananza, Yoshi and the Mysterious Book, Splatoon Raiders, Hyrule Warriors: Age of Imprisonment, Fire Emblem Fortune's Weave, Mario Tennis Fever, Star Fox, most other games, and builds of Mario Kart World and Pokopia, built by nxnative's own builder. Some games' builds come from a port's own fork of it (mkw-neo, No Lag Kart, kid-with-sword-remake and others).
- **MacNativeGames** ([ly05010419](https://github.com/ly05010419/MacNativeGames)): its own runtime and builder, for the games whose `game.json` has a `macnativegames` build. It has no Hermit front end and keeps its own shader lists.
- **xFractals' pokopia-native**: Pokémon Pokopia's default build, from [azmasm/pokopia-native](https://github.com/azmasm/pokopia-native) (its original repository is gone; that copy keeps its last version). joaoalvess' horizon-nx2 is the pick for MacBook Airs and 16 GB Macs.

A GitHub workflow (`.github/workflows/update-builds.yml`, every 5 minutes) moves each game to its engine's newest commit and adds the Switch 2 games nxnative gains a profile for, committing to `main` (`tools/engine/update.py --new-games --apply --compile --ci`); merge `main` into the working branch often. `tools/engine/patch.py` adds Hermit's front end (overlay on key 1, settings on key 2, no launch window, the shared shader list offer) to the other engines. A game can have several builds (`game.json` `builds` + `choose`), picked per Mac from players' reports (`games/<game>/reports.tsv`). Most games here are not test-built in Hermit: their pages and reports say what nxnative and players found.

**联机开发规则（2026-12-22）**：不涉及 Nextendo 的 LAN 联机版（局域网 / 公共房间 /
直接连接）直接在 `MKW` 分支的 `switch2mac` 工作树里开发、构建和测试，不再创建
`switch2mac-dev` 工作树或 `dev` 分支。只有明确需要 Nextendo 传输的开发才另开
分支。不要自动推送任何分支；只有 owner 明确要求时才 push。LAN 源码在
`tools/engine/lan/`，不要删除，合并或重置前要保留。以后所有新的联机版默认沿用
`docs/splatoon-raiders-lan-development.md` 的涂击队逻辑：只保留局域网、公共房间、
直接 IP/端口，不含 Nextendo；每个游戏使用独立游戏身份、`.lan` Bundle ID、
Build Family、Release ID、D1 游戏目录和按设备隔离的授权。联机版兼容的金手指
默认一并打包，构建时传 `--cheats <file>`，不再因为 `--lan` 而跳过。

Mario Kart World's LAN build is documented separately. Before changing or
rebuilding it, read
[`docs/mario-kart-world-lan-rebuild-runbook.md`](docs/mario-kart-world-lan-rebuild-runbook.md)
and preserve `tools/engine/lan/` before merging or resetting the worktree. Rebuilding the LAN version requires its release
hardening, Cloudflare migration checks and authorization reset procedure, not
just `build --lan`.

## Rules

- **Never commit or upload game content**: RomFS / ExeFS files, shader dumps (`*.ctl`, `*.code`), Metal libraries, saves, built apps, or screenshots and logs with the user's paths or personal data. `work/` and `.venv/` are ignored; keep it that way.
- **No keys or decryption here.** Hermit contains no decryption code and never reads key values, copies, stores or uploads keys (`check_keys` reads only the key names, to tell a wrong file). A Switch 1 game's files are opened by its builder with the player's own `prod.keys`, whose path only is passed to it (`hermit.py build --keys`); the path is hidden in every output (`HIDE` in hermit.py, `BuildStore.hidingKeys` in the app). Never add code that decrypts game files, even a header check: identify reads only the file names and NSP ticket names.
- **Never help anyone get games, keys or firmware**, in code, docs, issues or replies: no links, no names of sites, no "where to find". No console exploits, no online cheats. Hermit is non-commercial: no donation or payment links. See LEGAL.md; `tools/issue_guard.py` hides issues and comments that break this.
- **Respect the LAN authorization boundary**: read `AI_USAGE_POLICY.md`. Do not remove, forge, disable or bypass device binding, game-scoped grants, Session Grants, Cloudflare Access, revocation, code-integrity checks or release watermarks. General debugging, compatibility, performance and defensive security work remain allowed.
- **Ask before launching the game.** It takes the screen and plays sound. Never send it scripted inputs unless the user asks for that.
- **Ask before anything slow or large**: a build takes 20 minutes to hours (some games have over 100,000 shaders) and tens of GB of disk.
- **Always use `zip -y` for `.app` archives.** Portal apps contain symlinks into their Helpers bundles; without `-y`, ZIP follows them and packs the game data again. For Tears of the Kingdom the normal and low-memory special builds are 3 GiB volumes ending at `.z05` plus `.zip` (about 17 GB); an unexpected jump to `.z11` or about 34 GB means `-y` was omitted. Stop, delete only the bad archive, fix the command, and re-check the split with `bsdtar`.
- **Use the fixed Chinese output instructions templates.** Every successful Mac app output/upload folder gets `解压说明.txt` from `docs/templates/解压说明模板.txt` (fastzip first, SHA-256 only after a failure; do not add unrelated content). Every successful iOS/iPadOS build output/upload folder gets `iOS版本使用说明.txt` from `docs/templates/iOS版本使用说明模板.txt`, with the game's filenames, sizes, IDs, system requirement, data-copy steps, launch notes, limitations and integrity details filled in. Do not omit either note or use an English-only `README`.
- **Reports name the Mac.** `reports.tsv` keeps only reports that name the Mac (model, chip, memory), with their source; never a player's name or anything personal.
- A visual or performance change must not make the picture worse. Give every speed-up an off switch and have the user check the picture.
- Report memory in playtests. The goal is under 16 GB, so it runs on 16 GB Macs.
- Credit others: anything from another repository needs its licence checked and a line in NOTICE.md.

## Commands

```bash
./hermit.py setup
./hermit.py identify "<dump folder>"
./hermit.py builds <game>
./hermit.py build "<dump folder>" [--engine <id>]
./hermit.py run [VAR=value ...]
./hermit.py refresh
./hermit.py install
```

- **`identify`**: one JSON line for the app (the game, its builds, the one this Mac gets and why, players' reports).
- **`run`** and **`refresh`** are for Hermit's own engine (Mario Kart World): `run` runs the build from `work/` with a log in `work/logs/`, and writes control commands to `work/run/ctl.txt`. `refresh` also works for pokopia-native (Pokopia): it adds the shaders the installed game recorded (its first runs are black in places) to a build folder kept with `HERMIT_KEEP_BUILD=1`, then packs the app again for `install`.
- **App log:** `~/Library/Logs/nxnative/<title ID>.log`.
- **Performance summary:** `tools/porting/perf.sh [log]`.
- **Several builds of a game:** `game.json` `builds` + `choose` (by chip generation and memory, from `games/<game>/reports.tsv`); `build --engine <id>` overrides, `builds <game>` explains. Mario Kart World 1.0.0: `mkw-neo` (MacBook Airs, and 16 GB or less), `nxnative` (M3 or newer, and under 24 GB) and `switch2mac` (other Macs); 1.8.0: `no-lag-kart`, with `nxnative-mkw` as the other choice.
- **Shared shader lists:** one per game and build, `games/<game>/shader_list.tsv` (another build's: its `shader_list` file); `tools/shader_list.py stats` / `new` / `merge` / `collect` / `ship` (docs/porting.md § 4b). Never mix lists: each is for one game and one engine version.

## Where things are

| Need | Look at |
|---|---|
| Build steps | `hermit.py` |
| The app | `app/` (`app/ARCHITECTURE.md`; `app/tools/make_app.sh`, `--bundle-tools` for a release) |
| A game's builds, which Mac gets which, players' reports | `games/<game>/game.json`, `games/<game>/reports.tsv` |
| A game built with another engine, and the front end added to it (overlay, key-2 settings, no launch window) | `games/<game>/game.json` "engine", `tools/engine/patch.py`, `tools/engine/s2m_ui.m`; moving it to its build's newest commit: `tools/engine/update.py` |
| Game profile (build IDs, memory, flags, shader tables) | the engine's `dm/games/<title ID>/` (hermit-builds' for Mario Kart World, nxnative's for the others) |
| NVN2 → Metal | hermit-builds' `dm/gfx/nvn/nvn_mtl.m`, hermit-builds' `dm/host/hle_nvn.c` |
| Switch 2 system stubs, movies | hermit-builds' `dm/host/hle_nx2*.c` |
| Shader split / lowering / translation | hermit-builds' `dm/gfx/tools/nx2_split.py`, `nx2_lower/`, `dmsh_build.py`, hermit-builds' `dm/third_party/ryujinx/` |
| Diagnostic switches and control commands | `docs/porting.md` § 5 |
| Adding a game another port already runs | `docs/porting.md`, first section |
| Known Switch 2 pitfalls | `docs/porting.md` § 6, `docs/mario-kart-world.md` |

After changing translator tools (`dmsh_xlate_bin`, `dmsh_build.py`, `nx2_split.py`, ...), run hermit-builds' `dm/gfx/tools/dmsh_chain.py --header` (in that repository: commit there, then move Mario Kart World's `game.json` to the new commit), then rebuild (`build` or `refresh --force`). Otherwise the host refuses the libraries.
