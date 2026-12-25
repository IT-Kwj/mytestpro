# Changelog

## 2026-12-25 (2)

- **Games no longer ask you to send shaders their build already has.** This affected games built with a newer nxnative (since 2026-11-29). Build the game again to get the fix.

## 2026-12-25 (1)

- **Players' shader lists reach nxnative builds again.** nxnative changed how it stores its own list on 2026-11-29, and since then builds made with a newer nxnative left out rows that Hermit's players had sent. That affects 12 games, mostly Ocarina of Time and Mario Kart World. Build the game again to get them; it may take longer to prepare its shaders the first time.
- **Shader lists from an older nxnative version are no longer refused** for games like Hogwarts Legacy, when Hermit can tell they belong to the game.

## 2026-12-14 (3)

- **Pokopia: pokopia-native's black first run is now explained.** The first time you play, parts of the game look black (at first nearly everything): the game makes some of its shaders while it runs, so no build has them yet, and they're part of the game, so Hermit can't ship them. The build description, the message at the end of the build and the game page now say so, with the fix: play 2-3 minutes, quit, and build the game again, which adds the shaders the game recorded. Repeat if a new place is black later.
- **`./hermit.py refresh` works for pokopia-native builds**, for anyone building in Terminal with the build files kept (`HERMIT_KEEP_BUILD=1`): it adds the recorded shaders and packs the app again in a few minutes, instead of a full build. On an M1 Max the first refresh added 106 shaders in about 4 minutes.

## 2026-12-14 (2)

- **Pokopia: pokopia-native is now version 1.6.7**, from xFractals' new home for the project, pokopia-native.vercel.app. Hermit's copy at azmasm/pokopia-native checks the site every 6 hours and copies each new release, and Hermit follows it from there. 1.6.7 reads a `.nup` directly, converts more of the game's shaders, and built the whole game in about 25 minutes on an M1 Max. It stays the default build.
- **Pokopia has a new build: Recompia**, Dittobyte's recompilation of the game (GPL-3.0), which grew out of pokopia-native. Hermit installs its v0.25.4 Mac release, checked against its fingerprint, and adds an app to your Library that opens it; you set the game up in Recompia's own window. It keeps the game, saves and shaders (about 26 GB) in its own folder and updates itself. It's made for the game's update 3.0.0 and still accepts 2.0.1 for now. Not tested here beyond installing.

## 2026-12-14 (1)

- **Pokémon Legends: Z-A has a new build: MonZaMac**, lucabravi's own port of the game (MIT, based on Hexveil404's ZA Recomp). Hermit installs MonZaMac's v0.4.8 app and checks it against its fingerprint; then you set the game up in MonZaMac's own window from your base game, update 2.0.2 and prod.keys, or a Switch 2 Edition `.nup`. It has its own settings menu (F1) with resolution up to 4x, SMAA, MetalFX and a 60 fps mode, plus texture mods, save import from a console or emulator, and Play online through Lumiose Online, a separate fan-run service that asks your permission first. nxnative stays the default build. Its author plays it on an M5; it hasn't been tested on other Macs yet.
- **Pokémon Legends: Z-A – Switch 2 Edition:** the page now explains which `.nup` goes where. One with the Switch program goes to the Z-A page, where nxnative and MonZaMac both build it. One with the Switch 2 program stays here, with nxnative.

## 2026-11-29 (2): Hermit 0.5.1

- **Hermit updates itself more reliably** when it opens and when you check for updates.
- **If a game is built but can't be installed, Hermit now says why.**
- **New setting, Keep build files (Settings → Storage):** keeps everything a build made, so rebuilding is a few minutes quicker. It takes tens of GB per game. It's off at first: after a game installs, Hermit keeps its shader caches and removes most of its other build files.
- **Updating:** the app updates itself from 0.5.0. New installs use `Hermit-0.5.1.pkg`.

## 2026-11-29 (1)

- **Sending a shader list is more reliable.** The form has a file box and needs the file, so a list can't be sent without it. A new file in a comment is read by itself, even when the first one couldn't be used. Lists sent at the same time no longer get in each other's way, and the thank-you comes only once the rows are saved.
- **Shader lists go to the build that recorded them.** 37,139 rows players sent earlier for Ocarina of Time (kid-with-sword-remake and nxnative) and Mario Kart World (mkw-neo) are now also in the right build's list. Build the game again to get them; it may take longer to prepare its shaders the first time.
- **Mario Kart World's No Lag Kart build has a shader list of its own.**
- **Ocarina of Time (kid-with-sword-remake):** a setting that should stop the game from slowing down below 60 fps. It has not been tested in the game yet. Build the game again to get it.

## 2026-11-15 (1)

- **Mario Kart World 1.8.0 has a new build: No Lag Kart**, kingbumi31's version of nxnative tuned for update 1.8.0 (MIT). On its author's M2 Pro it holds 60 fps with one or two players and 30 with four in split screen, with almost no hitches. Hermit now picks it for a dump with the 1.8.0 update; Thijs2004's 1.8.0 version stays in the Build menu. It has been tested on one Mac so far: a "How it ran" report helps others with a Mac like yours.

## 2026-11-13 (1)

- **Hermit now removes a game's leftover build files once the game is installed** (the game unpacked, temporary files and the build's engine download: often tens of GB). The shader caches stay, so a rebuild is still quick.

## 2026-11-12 (4)

- **Pokémon Pokopia: pokopia-native is back** as the default build, from a copy of its last available version (3 November) kept at [azmasm/pokopia-native](https://github.com/azmasm/pokopia-native): xFractals' work, MIT. horizon-nx2 stays the pick for MacBook Airs and 16 GB Macs.

## 2026-11-12 (3)

- **Ready to play, in games built by Hermit, looks like Hermit:** the app's typeface, a compact header with the X beside the title, and a setting a switch takes over shows the value it sets (Frame rate under Frame generation; Render scale and the upscaler under Fast mode). Games get it at their next build.
- **Pokémon Pokopia:** pokopia-native is no longer available, so the game's other builds are offered instead.
- **Tidier repository:** texts and screens left from the app Hermit grew out of, old icon drafts, and Ocarina of Time's unfinished first build on Hermit's own engine are gone.

## 2026-11-12 (2)

- **`switch2mac.py` is now `hermit.py`** for people who build in Terminal: `./hermit.py build "<your dump>"`. The old command still works (it runs `hermit.py`), so nothing changes for the app or for older guides.
- **azmasm's builds have their own home:** [hermit-builds](https://github.com/azmasm/hermit-builds) (it was switch2mac-engine) opens on a `builds` folder with a page for each build (Mario Kart World, Ocarina of Time) and the branch its code is on. nxnative's own code, kept up to date, is in the fork [azmasm/nxnative](https://github.com/azmasm/nxnative).

## 2026-11-12 (1): Hermit 0.5.0

- **switch2mac is now Hermit.** A hermit crab moves into a new shell; your games move to your Mac. New name, new icon (a pixel crab with a terminal prompt in its shell), same app. Your library, settings, builds and saves carry over by themselves the first time Hermit opens. The repository is now `azmasm/hermit` (older links still lead here); `switch2mac.py` keeps its name for now.
- **Read the booklet:** open a game's case and click its booklet (or **Booklet**) to read about the game on paper pages: its introduction and description from its eShop page, publisher, release date, players, genre and age rating, then your keyboard's keys, how the game ran on Macs like yours (players' reports) and a page about your build. The shop's text is downloaded onto your Mac like the banners; none of it is in Hermit. Arrow keys, a click on a page or a controller turn the pages.
- **Ready to play:** pressing Play shows the game's settings first, so a game starts the way you want it. Games opened from Finder, the Dock or Spotlight show the same window (after their next build). A switch in Settings turns it off.
- **Hermit Mode** is the new name of "Close while playing": Hermit closes when a game starts, so the game gets all of your Mac, and opens again when you quit the game.
- **A game with no banner shows its own icon:** when the shop's list has no picture for a game, Hermit shows the icon from your `.nup` dump (a built game already showed its app icon).
- **Updating:** the app updates itself from 0.4.6 (older versions: install the package). New installs use `Hermit-0.5.0.pkg`; if the old `switch2mac.app` is still in Applications, Hermit asks once whether to move it to the Trash.

## 2026-11-11 (3): switch2mac app 0.4.6

- **New build of The Legend of Zelda: Ocarina of Time: azmasm's build.** nxnative with Ocarina pull requests merged ahead of upstream: faster foliage, fewer stutters (including area loads that froze late in a session or stayed at 20 fps), a first start in seconds, the leaf, mist and flower-bush picture fixes, and settings for Frame generation (30 drawn, 60 shown), Fast mode, Render scale and the Switch 2's full docked picture. On an M1 Max it plays at about 50-55 fps, or a steady 30 drawn / 60 shown with Frame generation at 1920x1080. The app recommends it on M1 and M2 Macs with 32 GB or more; other Macs keep their build, and **Build with…** offers it everywhere. Thanks to seedds and to everyone whose pull requests it carries (NOTICE.md names them).
- **The overlay names the build** you're playing (key 1), for example "azmasm's build" or "kid-with-sword-remake", after the game's next build.
- **Game names show properly in Finder:** a game whose name has a colon ("The Legend of Zelda: Tears of the Kingdom") showed with a "/" in Finder, because macOS can't show a colon in a file name. Built games are now named with a dash ("The Legend of Zelda - Tears of the Kingdom"); building a game again replaces its old copy, so you don't end up with two.
- **MacNativeGames builds name themselves in the overlay:** the grey line under the frame rate now says "MacNativeGames" instead of a commit code, like the overlay of the other builds. Its settings are unchanged. Build the game again to get it.
- **What's New is easier to read:** build updates show three lines with **More** / **Less** (nxnative's change notes now run to a page each), and hovering over text no longer pops up a box repeating it.
- **Ready for what's next:** switch2mac's next big release comes under a new name, and this version can update itself to it.

## 2026-11-11 (2): switch2mac app 0.4.5

- **The window moves only by its header:** a press and drag anywhere in switch2mac used to move the whole window, which got in the way of swiping through the game cases on the 3D shelves. A drag there now swipes the cases; the bar at the top (with the tabs) still moves the window, and a double-click on it still does what your Mac's title-bar setting says.
- **"azmasm's build" everywhere:** What's New, Performance and Share now use Mario Kart World's new build name too (the build menu got it earlier today).

## 2026-11-11 (1)

- **Mario Kart World's own build is now called "azmasm's build":** it was named "switch2mac", the same as the app, which confused players. Only the name changes: your installed game, saves and reports carry on, and `--engine switch2mac` still works. The game's overlay shows the new name after its next rebuild; What's New and Performance show it from the next app release.

## 2026-11-10 (4)

- **Two more MacNativeGames builds:** Super Mario Odyssey (1.3.0 / 1.4.1; 60 fps at 2560x1440 on an M1 Max in its own tests, sessions end after 20 minutes as MacNativeGames ships it) and Xenoblade Chronicles 3 (1.0.0 / 2.2.1 with its add-ons; 2.5 hours without glitches in its own tests), next to nxnative's builds under **Build with…**. Both need your Switch's firmware for the system fonts. Not built through switch2mac yet: tell us how they go.

## 2026-11-10 (3): switch2mac app 0.4.4

- **Games no longer start hidden:** with **Close switch2mac while playing** on, switch2mac now waits until the game is on screen before it closes. It closed half a second after starting the game, and a game that takes longer to go full screen (Tears of the Kingdom) was left running out of sight until its Dock icon was clicked. If a game hasn't shown after 45 seconds, switch2mac brings it to the front itself.

## 2026-11-10 (2)

- **Tears of the Kingdom 1.0.0 (MacNativeGames build):** loading a save near Zora's Domain and some other areas no longer crashes. switch2mac adds the fix lili2029 found on MacNativeGames #1742 (the game's own scenery memory made 64 KB) to every MacNativeGames build until MacNativeGames has it. Rebuild Tears of the Kingdom to get it.

## 2026-11-10 (1): switch2mac app 0.4.3

- **Quick try:** for nxnative builds with a shared shader list, the Build page offers a build of only the shaders players have actually used, in about half the time. It's handy for trying a game; a full build can follow later.
- **Every build says what it plays:** the Build page lists each build with the game version it plays. A build that doesn't fit your files is shown in red with the reason. A MacNativeGames build that is known to fail (wrong update, missing firmware) is stopped before it starts. You can leave an update out, choose a firmware folder, try **Your own build…** from a fork's link, or **Clear** the page.
- **MacNativeGames builds** show their four steps (game code, game data, startup shaders, the app) with the time left. Their Homebrew packages are optional rows in Build tools, installed during setup when Homebrew is there.
- **Library:** Switch files are recognised by name, and a file with no build yet is listed with a note instead of hidden. Apps made by MacNativeGames (Tears of the Kingdom and others) now show as built. An update file chosen by mistake switches to its base game.
- **Settings › Where your files are:** every place switch2mac and your games keep files (games, saves and settings, build leftovers, logs, your dumps and keys folders), with sizes and Show in Finder. Nothing there deletes. **Uninstall** now removes everything switch2mac put on your Mac except your games, their saves and your own files, and says so first.
- **Clearer words:** builds are named after their project (nxnative, switch2mac, MacNativeGames, a person's fork), with no more "engine". The library setting is called "Your games folder". What's New explains its coloured dots.
- **In game:** the performance overlay (key 1) shows the build's name at the right edge of the box. The settings panel (key 2) fits its rows to the window, so the last ones are no longer hidden.
- **Quitting during a build asks first:** "<game> is still building", with **Keep building** or **Quit and stop the build**.

## 2026-11-08 (3): switch2mac app 0.4.2

- **Storage:** a new **Settings › Storage** card shows what building leaves on your Mac (each game's build files and engine copies no build uses), with their sizes, and one **Clean up** button. Your games, saves, settings, the games' own shader caches, your dumps and keys always stay; a later rebuild only takes longer. Engine copies no build uses are now also removed after each build.
- **The Build page shows what's in your file:** the update or DLC inside an `.nsp`, a card image or a `.nup`, or a dump folder's update, read from the file's plain table of contents (nothing is decrypted). A `.nup` a build can't read directly is unpacked for it.
- **133 more Switch games:** every Switch game nxnative has a profile for gets a page with its tested build, shared shader list and reports, and the update bot checks them once a day. Smash Bros. Ultimate, Octopath Traveler 0, Metroid Dread, Kirby and the Forgotten Land and Mario vs. Donkey Kong offer nxnative's build beside MacNativeGames'.
- **Fixed:** an opened game case could get stuck and ignore every click while a game ran; app builds stopped with "run switch2mac setup first".

## 2026-11-08 (2)

- **Legal and housekeeping:** clearer LEGAL.md (what switch2mac is for, what it never does or helps with), licences shipped inside the app, an automatic guard against keys and game links in issues, a Problem form, and an up-to-date README and credits.

## 2026-11-08 (1): switch2mac app 0.4.1

- **Downloads open again:** the app now comes as an installer, `switch2mac-0.4.1.pkg`. macOS called the downloaded 0.4.0 (and 0.3.4) app "damaged" with no way to open it: switch2mac has no paid Apple Developer ID, and the zip's signature was also broken by files written into it after signing. The installer gets the usual **Open Anyway** in Privacy & Security once, and the app opens normally after that. The zip stays for the app's own updates, and its signature is checked before every release.
- **Settings:** "While you play" is now one switch, **Close switch2mac while playing**: on, it closes when a game starts and opens again when you quit; off, it stays open and comes back to the front.
- **Setup:** the first-start pages talk about Switch and Switch 2 games and what switch2mac needs them for (no iPhone or iOS SDK talk, Switch games' own prod.keys mentioned, + Build game instead of the old Builds page).

## 2026-11-07 (1): switch2mac app 0.4.0

- **Switch games:** build your Nintendo Switch games too, from their `.nsp` / `.xci` files and your own `prod.keys` (passed to the builder only, never copied, kept or uploaded: see LEGAL.md). Their update and DLC are found beside them by title ID, or added on the Build page; a cartridge with two games builds the one you pick. Super Mario Bros. Wonder built and played at 60 fps on an M1 Max.
- **More builds per game:** [MacNativeGames](https://github.com/ly05010419/MacNativeGames) (MIT, credited in NOTICE.md) is a new builder, recommended for **Tears of the Kingdom** and **Breath of the Wild** (new game pages, not built here yet), with nxnative's builder beside it.
- **A new Library:** your games as 3D game cases in a **Carousel**, a **Flipbook** or a **Stack**, or as **Covers**, or the **Row**. Click a case to open it (the booklet and cartridge slide out), click it again to play; drag, scroll, the arrow keys or a controller browse. Retail box fronts from GameTDB and the LaunchBox Games Database are downloaded onto your Mac (Settings › Box art turns them off). After [PyroCade](https://github.com/Pyrodrifter/PyroCade)'s look (MIT; idea only, no code or assets).
- **Sounds:** a soft glass tick as you move through your games, a lighter one on hover; the speaker in the Library's bar mutes them.
- **Controllers:** the 3D views, the open case, the view and console switches all work with a controller.
- **Light while you play:** switch2mac lets go of its pictures while a game runs. **Settings › While you play** chooses whether it stays open, comes back when the game quits, or closes and opens again after; if your Mac runs short of memory during a game, it offers to close.
- **Lighter overall:** pictures read at the size they're shown, one loader for all of them (a long build could push the app past a gigabyte), and the 3D views draw only while something moves.
- **New icon:** the same laptop between its green and red grips, now with a warm gold glow and no "2" on the screen.
- **Fixed:** a game from the Library opened the Build page as an iPhone build; the app no longer asks for the iOS SDK; Build updates in What's New show five, then Show more.

## 2026-11-06 (9): switch2mac app 0.3.4

- **`.nup` files in the app:** the Build page's **Choose folder or .nup…** takes a `.nup` file as well as a dump folder, and the app says so where you choose your dumps (one folder or `.nup` file per game).

## 2026-11-06 (8)

- **`.nup` dumps:** a game packed as one `.nup` file can be built as it is: choose the file, or a folder that holds it. The app reads which game and version it is and recommends a build that opens it (every build on nxnative's builder; Mario Kart World's switch2mac build still needs a dump folder). A copy cut short is caught before anything is built. Choosing the `.nup` file itself in the Build page needs the next app release; a folder holding it works now.

## 2026-11-06 (7): switch2mac app 0.3.3

- **What's New:** the News dates now show the day each change was published, wherever you are (west of UTC they showed the day before).
- **Shader lists:** after **Send**, only the file to drag in is left in the folder (an emptied file beside it was being sent instead), and every list sent is now checked and added within minutes, with a thank-you on the issue: everyone's next build prepares those shaders. Files attached in a comment count too.

## 2026-11-06 (6)

- New builds from other Mac ports (all MIT, credited in NOTICE.md): **Mario Kart World** gets [mkw-neo](https://github.com/MenAtCafe/mkw-neo) (a race in about 4 GB) and [nxnative-mkw](https://github.com/Thijs2004/nxnative-mkw) (the first build for update 1.8.0); **Donkey Kong Bananza** and **Pokémon Pokopia** get [horizon-nx2](https://github.com/joaoalvess/horizon-nx2), tuned on a fanless MacBook Air.
- The recommended build now looks at your dump first, then your Mac: a build is only recommended for game versions it plays (Mario Kart World 1.8.0 gets the 1.8.0 build), then 16 GB or less and MacBook Airs get the lightest build, and other Macs keep the builds they had. Ocarina of Time's kid-with-sword-remake is now also recommended on Macs with 16 GB or less.

## 2026-11-06 (5)

- The Legend of Zelda: Ocarina of Time: on a MacBook Air the app now recommends the kid-with-sword-remake build, which was made and tested on one; other Macs keep nxnative's build.

## 2026-11-06 (4)

- The Legend of Zelda: Ocarina of Time gets a second build: [kid-with-sword-remake](https://github.com/cheemu21/kid-with-sword-remake), cheemu21's nxnative port of the game (Ocarina fixes ahead of upstream, a 30 / 60 fps frame step, MetalFX upscaling). Pick it with **Build with…**; nxnative's build stays the default. Thanks to cheemu21.

## 2026-11-06 (3)

- Shader lists: The Legend of Zelda: Ocarina of Time's build gains 796 rows (#19, #21); Mario Kart World's nxnative build gains 246 rows (#20). A list recorded with an earlier nxnative commit is now taken when every shader it names is in the current build.

## 2026-11-06 (2)

- Shader lists: The Legend of Zelda: Ocarina of Time's build gains 10,067 rows (#18); Mario Kart World's nxnative build gains 2,246 rows (#16, #17).

## 2026-11-06 (1): switch2mac app 0.3.2

- **What's New:** a new game's line now says only when it was added and which engine builds it. The build page already marks untested builds.
- New game: The Legend of Zelda: Ocarina of Time, built with nxnative.

## 2026-11-05 (12): switch2mac app 0.3.1

- **A new icon:** the Mac-as-handheld, now lit from behind with a warm glow and standing on a lit floor.
- **What's New opens straight away**, and News shows five more at a time (Show more) instead of everything at once.
- **Performance:** a run's numbers line up in even columns.
- Shader lists: Mario Kart World's nxnative build gains 8,503 rows (#13, #14, #15). Lists sent for a game's second build now reach that build.

## 2026-11-05 (11)

- Shader lists: Mario Kart World's switch2mac build gains 1,049 rows (#11).

## 2026-11-05 (10): switch2mac app 0.3.0

- **New What's New tab.** News about switch2mac first (the newest five, Show all for the rest), then new games, every build update day by day, and nxnative's latest changes with the games each one names. A dot on the tab shows something arrived since you last looked.
- **Update available in the Library.** When a newer build of one of your games is out, its banner says so: click to see what changed since your build, and Rebuild (your saves are kept).
- **Performance shows your last 20 runs** as a history: the newest in full, the others one line each; click one for its numbers and Share.
- **+ Build game replaces the Builds tab.** It opens the build page, and shows a running build.
- Builds now update reliably: GitHub's updater runs on a Mac with Xcode 27, which nxnative's newest code needs.

## 2026-11-05 (9)

- Builds now check for updates every 5 minutes instead of every 30 (the shortest GitHub allows; GitHub sometimes starts a check a few minutes late).
- Shader lists: Mario Kart World's nxnative build gains 388 rows (#10).

## 2026-11-05 (8): switch2mac app 0.2.0

- **New Performance tab** in the app, between Builds and Settings. It shows your last three game runs: average, lowest and highest frame rate, 1% low, peak memory, and GPU and CPU use, read from the game's own log when it closes. Nothing leaves your Mac.
- **Share** on a run fills in the How it ran form for you (game, build, your Mac's model, chip and memory, macOS, frame rate, memory) and lets you add a comment; you check it on GitHub and press Create.
- The How it ran form's Game and Build questions are now text boxes, so the app can fill them in.

## 2026-11-05 (7)

- **Tell others how a game ran, and it's added for you.** Fill in the How it ran form (now with Star Fox, the build version and untested builds): it is read automatically and becomes a row in the game's reports, once a maintainer has checked it. Reports now record their date and build version.

## 2026-11-05 (6)

- **Builds now keep themselves up to date.** Every 30 minutes GitHub checks each game's engine for a newer version, and nxnative for new Switch 2 games; anything that passes a compile check is added here automatically, and your app picks it up when it opens.

## 2026-11-05 (5)

- New game: **Star Fox**, built with nxnative. nxnative reports it plays through the title, the prologue and the tutorial flight at 56–60 fps on an M4 Pro.

## 2026-11-05 (4)

- **Try any Switch 2 game on any engine.** Every game can be built on each engine switch2mac knows (switch2mac's, nxnative's, pokopia-native's) as an **untested** build, and so can Switch 2 games switch2mac has no page for yet. Each engine guesses a starting profile from the game's own files. Untested builds will often fail: they're for trying, and for anyone who wants to take a game further in a port of their own.
- The performance overlay now shows which engine the game was built with, next to the frame rate (the detailed view shows its version too). It appears after your next build of a game.
- A damaged dump now stops the build at its first step and says how to fix it.
- App fixes, coming in the next app release: a game you build shows in the Library straight away; the Build menu starts on the build recommended for your Mac; untested builds ask before you pick them.
- A new report for Mario Kart World on nxnative's build (M1 Max, 64 GB). Pokopia's pokopia-native build moved to its newest version.

## 2026-11-05 (3)

- The README now starts with the app: download it, open it, choose your dump folder, press Build. `Build a Game.command` is gone; the Terminal commands are still there.
- New **How it ran** form on the Issues page: tell others how a game runs on your Mac. Each game's reports and the build your Mac gets come from these.
- Builds moved to their newest upstream versions: Donkey Kong Bananza (the white Donkey Kong fix), Mario Kart World's nxnative build (fewer stray bright dots), Yoshi and the Mysterious Book (395 more shaders), Pokopia's pokopia-native build, and Mario Kart World's own engine.
- Switching a game between its builds keeps what each build learned, so switching back doesn't bring back first-play stutter.
- App bug fixes, coming in the next app release.
- Docs updated for nine games and three engines.

## 2026-11-05 (2)

- Five more Switch 2 games, built with nxnative: **Yoshi and the Mysterious Book**, **Splatoon Raiders**, **Hyrule Warriors: Age of Imprisonment**, **Fire Emblem Fortune's Weave** and **Mario Tennis Fever**. Like Donkey Kong Bananza, they start straight into the game, with the performance overlay on key 1 and the settings on key 2. None has been test-built in switch2mac yet: each game's page says what nxnative and players report. Thanks to seedds and nxnative's contributors.
- **Pokémon Pokopia now has two builds**: xFractals' pokopia-native (the default, about an hour to build) and nxnative's (2.0.1 only; it builds all ~131,000 shaders, which takes hours and over 200 GB of disk).
- Every game now has a **reports table** (`reports.tsv`): how it ran on players' Macs, from GitHub issues and nxnative's notes, with fixes noted. Mario Kart World's adds nxnative's build on 16 GB Macs (60 fps on an M6, 36–40 on an M1 Pro) and update 1.8.0 on 24 GB Macs.
- The switch2mac app no longer contains the prod.keys and cheats code it inherited from NX2Apple; switch2mac never used either.

## 2026-11-05

- New: the **switch2mac app** (preview). Choose your dump folder, press Build, and the game lands in Applications, with a library of your built games and their eShop banners (downloaded onto your Mac, never stored here). It shows your Mac's chip, memory and macOS. Download it from [Releases](https://github.com/azmasm/switch2mac/releases/latest) (version 0.1.0; the README says how to open it the first time). Its design comes from NX2Apple (MIT), with thanks to LNPANDY and its contributors.
- **Mario Kart World now has two builds**: switch2mac's engine, and nxnative's (with switch2mac's overlay and key-2 settings). Macs with less than 24 GB of memory, and M3 or newer Macs, get nxnative's build; M1 and M2 Macs with 24 GB or more get switch2mac's. `./switch2mac.py builds mario-kart-world` shows which one your Mac gets and why, and `--engine` builds the other. In the app, a Build card shows the same, and Manage → "Build with …" switches. Your save is kept when you switch.
- How each build ran on players' Macs is now kept in `games/mario-kart-world/reports.tsv`, and the choice above is based on it.
- Each build has its own shared shader list. The two engines name shaders differently, so their lists can't be mixed.

## 2026-11-04 (3)

- Mario Kart World's engine now lives in its own repository, [switch2mac-engine](https://github.com/azmasm/switch2mac-engine) (a fork of nxnative). switch2mac fetches it when building, the same way it fetches the other games' engines. Engine bugs and fixes go there; everything else stays here.

## 2026-11-04 (2)

- New: **Build a Game.command**. Double-click it, drag your dump folder in, and the game ends up in Applications. A Quick start at the top of the README walks through it.
- Clearer setup: anything missing is named with its fix, a new enough Python is found automatically, and the build checks free disk space first.
- Mario Kart World: a warning that 16 GB Macs may not run it smoothly yet (work on memory is under way), and 477 more shared shaders from the first player submission.
- Donkey Kong Bananza and Pokopia: statuses now say what their builders and players have verified.
- Sending a shader list is simpler: a shorter form, a shorter Send dialog with a ? button, and an "Is sending safe?" section.

## 2026-11-04

- Two more games: **Donkey Kong Bananza** (built with nxnative's build) and **Pokémon Pokopia** (built with xFractals' pokopia-native). Like Mario Kart World, they start straight into the game, with the performance overlay on key 1 and their settings on key 2. Not yet tested in switch2mac. Thanks to seedds (nxnative) and xFractals (pokopia-native).
- Shared shader lists for every game, each kept to its own game and build. When you close a game, the app offers to send the shaders and pipelines it built through a GitHub form; the game never uploads anything by itself. Idea and approach from MacNativeGames.
- Donkey Kong Bananza and Pokopia follow their builds' updates.
- Tidier repository: one README for every game, and each game's page has its own build steps.

## 2026-11-03 (3)

- Handheld console mode: the 3D scene no longer stays black in races. Four run-time shaders that only handheld mode uses are now taken from the dump, plus 13 more shared pipelines. On an M1 Pro, handheld mode runs races at a locked 60 fps. Thanks to lecjaksdav-ship-it ([#1](https://github.com/azmasm/switch2mac/pull/1)).

## 2026-11-03 (2)

- Builds now work on every macOS 26 version: the app is built for the macOS of the Mac that builds it, instead of nxnative's fixed 26.6 minimum. Thanks to lessy2020 on Reddit for finding and testing this on macOS 26.5.
- `setup` checks the macOS version (macOS 26 or later is needed for Metal 4).

## 2026-11-03

- README: the requirements now say **macOS 26.6 or later**. Apps built with switch2mac do not open on older versions (reported on macOS 26.5.1).

## 2026-11-02: first release

- Native Mac builds of Switch 2 games, built on nxnative. First game: Mario Kart World 1.0.0 (~58 fps in races on an M1 Max).
- Complete first launch: run-time shaders taken from your dump.
- Shared pipeline list: a one-time preparing screen instead of stutter in recorded places (idea from MacNativeGames).
- Porting guide (docs/porting.md) and notes for AI coding assistants (AGENTS.md).
