# TamaPoke East Blue 1.51.0

**[Download the East Blue installer](https://github.com/LordTaylor/TamaPokeBattle/releases/download/v1.51.0-east-blue/TamaPoke-East-Blue-1.51.0.zip)** · [Release and checksums](https://github.com/LordTaylor/TamaPokeBattle/releases/tag/v1.51.0-east-blue)

[Install from your browser](https://lordtaylor.github.io/TamaPokeBattle/) or use the ZIP above. Back up your game and leave **Erase device** unchecked. Unzip the download, run `python3 -m http.server 8000 --bind 127.0.0.1` in the extracted folder and open `http://127.0.0.1:8000/` in desktop Chrome or Edge with internet access.

## New in 1.51.0

- **Evolution asks once.** If you keep the form, the big question does not come back for it. A small red **EVO** button stays above **JOY**, so you can still evolve whenever you like.
- **The big button no longer covers a creature that cannot evolve yet.** The small button shows instead; tap it to see what is missing.

Tried in the simulator, not on a real board yet.

## New in 1.50.0

- **East Blue sleeps, eats and gets hurt.** All ten East Blue characters have their own pictures for it.
- **No creature leaves on a single tap.** A neglected companion asks for food instead.
- **The trade screen opens at once** after you tap Trade.
- **Proper Polish texts** with Polish letters and whole words.

None of this has been tested on a real board yet.

## New in 1.49.0

- **Battles tire your companion.** Wild battles, East Blue duels and throws cost energy, and sleep brings it back. See the energy rules below.
- **Legendaries are rare.** About one wild meeting in a hundred is a legendary.
- **Every battle shows blows.** Creatures lunge, get hit and dodge in wild, league, raid and trainer battles.
- **East Blue in the wild.** Luffy and the others can be met and caught, and have their own Pokédex page. Travel to East Blue, after Paldea, to meet only them.
- **Walking and sleeping without a card.** Every Pokémon with such artwork walks and sleeps on the board alone. The rest hop when they walk and breathe while they sleep.
- **Easier menus and minigames.** Taps are more forgiving, every minigame starts, pauses and ends the same way, and each game has a picture.
- **East Blue over radio.** Luffy and the others can battle, raid, trade and play chess with another board. Update both boards for trainer battles, raids and gifts.

None of this has been tested on a real board yet.

## New in 1.48.0

**Very easy chess** — A new first level in the chess menu, for someone who has just learnt how the pieces move. The computer often plays a weak move, leaves pieces unprotected and overlooks most mates in one, but it still takes a free queen. A win gives +1 defence and joy, the same as **Easy**.

## New in 1.47.0

**Chess for two** — Choose **2 players** in the chess menu on two boards that lie close together. Compare the codes and tap **Ready** on both. Colours are drawn, and Black sees the board turned round. Each player moves on their own board. If the boards lose each other, the game waits up to two minutes. After 20 moves in total, whoever leaves loses; before that the game is just called off. Both boards need a version with this mode.

![Comparing codes, playing Black and a win, rendered in Polish (a ball stands in for each companion)](docs/pocket/Chess-two.png)

Two-player chess was tested with simulated radio, not yet on two real boards.

**Update button** — The browser page now has **Update**. It saves a backup, keeps your save, team and Pokébox, and never erases the board.

## New in 1.46.0

**Chess** — Open **Play**, go to the second page and choose **Chess**, then **Easy**, **Normal** or **Hard**. You play White. Tap a piece to see its moves, then tap a marked square. You can slide your finger before letting go, or drag the piece. A win gives defence (+1, +2 or +4) and joy. A draw or a loss still gives some joy. Leaving a game gives nothing, and switching the board off ends it.

![Moves, promotion and leaving a chess game, rendered in Polish](docs/pocket/Chess.png)

**River Rush** — A river seen from above, like an old handheld racing game. Tap the left or right half of the screen to move your boat one lane and steer around the rocks. It is on the second page of **Play**, below Chess.

**Endless** — A fourth level in **Wild Run** and **River Rush**. There is no time limit: the round gets faster, brings more obstacles and ends when you lose all three lives. Each Endless mode and River Rush keep their own record, saved with the game and included in backups.

![Level picker with Endless, River Rush and an Endless run (a placeholder stands in for the companion)](docs/pocket/River.png)

**Fixed in 1.46.0**

- League and raid rewards wait until your bag has room, shown as `x9 +1`. Before, a full bag lost them.
- A creature you catch is saved at once, so switching the board off on the choice screen no longer loses it.
- Setting the clock back keeps today's steps, trips and the care streak. A single wrong clock reading during play no longer ends an expedition.
- A training reward no longer gets stuck when all three stats reach 100 during the trip.
- The trade time limit starts again when the partner is found.
- Walking saves the game far less often.
- The browser installer asks before erasing. Before, it erased the whole board, including your save, without showing the **Erase device** box.

**Fixed in 1.45.1**: a new game gives you the starter you pick. Before, leaving the starter picker open for 3 minutes, or switching the board off there, could give you a different creature.

## New in 1.45.0

Open **Play**, pick a game and choose **Easy**, **Normal** or **Hard**. All five games start with three lives. Difficulty changes the pace and how precise you need to be. Records are shared across levels.

- **Wild Run** — Tap to jump over rocks and logs.
- **Berry Rain** — Hold the board level when choosing difficulty. Tilt right as you tap **START**, then tilt to move. You can also drag your companion. Avoid crossed-out berries.
- **Egg Guard** — Drag the shield around the egg to block incoming rocks.

![Wild Run, Berry Rain and Egg Guard rendered in Polish](docs/pocket/Games.png)

The first obstacle in each of these three games is practice. Cleaning and the type quiz also have difficulty settings. Adventure and wild encounters keep their own rules.

Open the food menu for a **Buddy-Buddy Poffin**, **onigiri**, **muffin** or **water**. Swipe left for berries.

![Difficulty picker and food options in Polish](docs/pocket/Hearts.png) ![Food and berries](docs/pocket/Snacks.png)

## Raise an East Blue companion

Choose Luffy, Zoro, Nami, Usopp, Sanji, Smoker or Chopper. Tap **East Blue** in the last row of the region picker, after Paldea, then select a portrait and press **Choose** to raise that companion. Back returns to the picker. In an existing game use **Play → Adventure → East Blue → Add to team**, then switch in **Team**. Chopper can evolve at levels 5, 12 and 20 with good care. Since 1.49.0 they also fight, raid, trade and play chess over radio like any Pokémon; both boards need the same version.

The seven characters also turn up in the wild as rare finds. Travel to **East Blue**, after Paldea, to meet only them. Caught and raised characters fill their own Pokédex page; Chopper’s other forms come only from evolution.

![Region picker, starter selection and Chopper at home, rendered in Polish](docs/pocket/East-Care.png)

The optional six-duel adventure still has its own temporary transformations after wins 1, 3 and 5. They do not change your companion at home.

![Chopper forms and combat rendered by the game](docs/pocket/Chopper.png)

Build with `bash tools/build_world.sh`. The indexed graphics are already in the firmware. To regenerate them, run `python3 tools/pack_east_blue.py SHEETS OUTPUT` with Pillow and the six supplied One Piece GBA sheets plus the Great Pirate Colosseum 3DS sheet. Copy the generated header into `firmware/catalog/` and run `python3 tools/east_companions.py`. No microSD update is needed. The sleep, eat and hurt frames are strips in `tools/assets/east_care/`; edit those and run only the second script.

## World features


[![Install over USB](https://img.shields.io/badge/Install_over_USB-GitHub_Pages-07584a)](https://lordtaylor.github.io/TamaPokeBattle/)
[![Get the release](https://img.shields.io/badge/download-1.51.0--east--blue-087f71)](https://github.com/LordTaylor/TamaPokeBattle/releases/tag/v1.51.0-east-blue)
![Pokédex](https://img.shields.io/badge/species-994-e45242)
![Regions](https://img.shields.io/badge/regions-10-4857a5)

Raise a companion on the **Waveshare ESP32-S3-Touch-AMOLED-1.75**. Walk through ten regions, hatch eggs, challenge the Kanto league, and raid or trade with a friend on a second board.

> **Thank you, [ShadowEnemyx](https://github.com/ShadowEnemyx/TamaPoke), for sharing the expanded TamaPoke project that we forked to build World.** Your work on the round display, care and exploration gave us a game we could pick up and play together. Thank you to [socquique](https://github.com/socquique/TamaPoke) for creating the original TamaPoke, and to the SpriteCollab artists for bringing these companions to life.

**[Install in your browser](https://lordtaylor.github.io/TamaPokeBattle/)** · [Download the installer](https://github.com/LordTaylor/TamaPokeBattle/releases/download/v1.51.0-east-blue/TamaPoke-East-Blue-1.51.0.zip) · [All files and checksums](https://github.com/LordTaylor/TamaPokeBattle/releases/tag/v1.51.0-east-blue) · [Instrukcja po polsku](WORLD_PL.md)

![Three pages of the region picker captured on a 466 × 466 board](docs/pocket/Regiony.png)

These earlier captures show the ten Pokémon regions in Polish. The new picker adds East Blue after Paldea. **New games start in English.** To change languages after setup, swipe down on the home screen and tap the language control. Existing language choices are preserved. Some newer prompts use English outside Polish.

## Install East Blue

Open the **[East Blue USB installer](https://lordtaylor.github.io/TamaPokeBattle/)** in desktop Chrome or Edge. Connect the board with a USB data cable. If it already has the game, click **Update** and choose the board’s port: the page saves a backup and never erases your save. For a new board, click **Install on a new board**. Wait for the board to restart. You can play without a microSD card.

### Alternative local installer

1. Download and extract **TamaPoke-East-Blue-1.51.0.zip**. Use Chrome or Edge on a computer with internet access and a USB data cable.
2. Open a terminal in the extracted folder containing `index.html`. Run `python3 -m http.server 8000 --bind 127.0.0.1` (Windows: `py -m http.server 8000 --bind 127.0.0.1`).
3. Open [the local installer](http://127.0.0.1:8000/index.html), click **Install 1.51.0-east-blue**, and select the board. Wait for the restart, then stop the server with Ctrl+C.
4. Standing, walking and sleeping work without a card. For the other animations (attack, hurt, eating and gestures), extract [optional Pokémon animation pack](https://github.com/LordTaylor/TamaPokeBattle/releases/download/v1.51.0-east-blue/TamaPoke-East-Blue-1.51.0-microSD.zip) to the card root so the files sit directly inside `/mons`. Back up existing files before replacing them. Insert the card with the board powered off.

> **Updating?** Back up your game first. Keep **Erase device** unchecked and use the same 16 MB partition layout. On versions before 1.38 the backup holds only the active companion and progress, without the reserve team or trainer name. Save again after updating to get the full file. The older Gen 3 installer in `web/index.html` serves 1.36.2. Use **index.html** for this release.

## Back up and restore

Open the [installer page](https://lordtaylor.github.io/TamaPokeBattle/#backup) in desktop Chrome or Edge.

- **Save backup** writes one file with your active companion, team, Pokébox, Pokédex, progress and settings. It stays on your computer. It also contains the nicknames from your battle history and the board IDs behind your badges.
- **Restore from file** checks the file, shows what will change and saves your current game first. The board then restarts. If power is lost, it finishes on the next start.
- **Undo last restore** brings back the game from before the restore.
- With a microSD card inserted, the game also keeps daily copies on the card. To restore one, swipe down on the home screen, tap **Info**, then **Card backups**.

Full restore and undo need version 1.38 or newer on the board. Keep it connected until the page says it is done. From a terminal, `python3 tools/backup_cli.py save` does the same (it needs `pyserial`).

## Your first game

Use the arrows below the list to see Kanto, Johto, Hoenn, Sinnoh, Unova, Kalos, Alola, Galar, Hisui and Paldea. Tap a region, preview one of its three starters, confirm, then enter your trainer name. The Pokédex counts 994 entries: the ten East Blue forms (EB01 to EB10) and 984 species with available graphics. Hisui shares its starters with other regions. On an existing save, swipe sideways and tap **Regions** to filter the Pokédex without starting over.

![Home screen, type attacks and the choice after a catch](docs/pocket/pocket-screens.png)

### Battle and catch

Check the effectiveness percentage before choosing an attack. When you get a chance to catch, watch the moving ring for up to four seconds. Tap anywhere when the ring reaches the marked band. A hit catches the Pokémon immediately. Rarer species have narrower bands.

![Catch timing and target band](docs/pocket/Lapanie.png)

### Collect and trade

Open **Box → From team**, select a reserve ball and tap **To box**. To bring a companion back, tap its portrait and **To team**. If the team is full, **Make room** lets you store a reserve first. Tap **Species** for the catch register.

![Pokébox transfers, full team and species register on a board with sample data](docs/pocket/Pokebox.png)

**Team** holds one active companion and up to five playable reserves. The **Pokébox** stores up to 400 more. You can trade from the team or straight from the Pokébox.

- Mark a favourite with the heart. It cannot be released, traded away or run off.
- To release a creature, hold the button for two seconds.
- Filter the Pokébox by favourites, Shiny or region, and the Pokédex by missing species.

1. On both boards, open **Team**, select an occupied reserve ball and tap **Trade**. A creature in the Pokébox has the same button.
2. Compare the four-digit code and both offers. Only confirm if both screens agree. Keep the devices close until both finish.
3. If interrupted, open **Team** again and use **Resume trade**. See [recovery instructions](WORLD_PL.md) before resetting either board.

Trade with trusted people nearby. ESP-NOW works without a router and does not encrypt these offers. A sleeping companion can stay asleep while you trade a reserve.

### Dress up your companion

Open the profile, preview a hat and save it for that individual. You can also take it off.

![Hat picker with straw hat, slipper, mouse, crown, frog and wizard designs](docs/pocket/Czapki.png)

See the [Polish interface guide](WORLD_PL.md) for trading and recovery. The gameplay illustrations above are Polish previews. The three region screens were captured on the device.

### Adventure

Open the profile and use the arrows until you reach **Adventure**.

- **Travel** picks the region where you meet wild Pokémon. The weather changes every six hours and favours some types. It is made up by the game and needs no internet or location.
- **Incubator** holds one egg. Choose a walk of 500, 1,500 or 3,000 steps. Longer walks give rarer eggs.
- **League** has eight Kanto leaders and a final. Rivals follow your level, so any starter can win. The creatures and leaders are our own line-up.
- **Album** keeps your last 50 events and twelve goals. Goals unlock small extras such as a balloon or glasses.
- **Together** starts a raid with a friend or swaps one gift a day. Pick the same option on both boards and compare the codes.

Wild battles and East Blue duels cost 15 energy and each throw costs 10, so a full bar lasts for about four catches. Running away gives nothing back. Below 25 energy the pet is too tired and needs to sleep, which fills an empty bar in about 17 minutes. Food only lifts energy to 24, and the whole team shares one bar. League battles and raids are free.

About one wild meeting in a hundred is a legendary. Eggs hold one in at most 2% of cases, and their catch window is the narrowest.

Good and Great balls make the catch window wider. Meeting the same species several times in a row raises the Shiny chance.

### Walking rewards

Walking counts with the display on or off and also while USB is connected once
the cadence filter confirms real rhythmic steps. Single bumps are rejected.

- Daily rewards: **500 / 2,000 / 5,000** steps
- Lifetime trail ranks: **10,000 / 50,000 / 100,000 / 250,000** steps
- Walking slowly raises JOY and BOND within daily/hourly caps
- Daily and lifetime steps improve wild Shiny odds and catching slightly

## Basic controls

- Tap the Pokémon: pet it and play its synthetic chirp in the full sound mode.
- Swipe sideways: Pokédex/gallery.
- Swipe up: Profile, Personality, Daily, Species, Battle, Medals, Progress,
  Expedition and Steps/Trail cards.
- Swipe down, or tap the gear at the bottom: clock, language, sound, power saving. Hold **+** or **-** to change the time faster.
- Tap **?** at the bottom: help.
- **Play**: every game has a picture. It starts with the rules and **START**. The button with two bars at the bottom pauses it: **Keep playing** counts down from 3, **Back** returns to the game menu. **Punch Bag**, on the second page, trains attack for 10 seconds.
- Open the profile: tap the name to rename, or tap **Release** to let the companion go (a confirmation follows).
- Short PWR press: display on/off. Long PWR press: full power-off.

Four needs decay over time: **FOOD, JOY, ENE and HYG**. Evolution requires the
species' level and at least three of those four values strictly above 40.
Evolution, release and runaway are always shown as decisions and do
not complete unseen in the background. The big evolution prompt appears once per
form: if you keep the form, a small red **EVO** button stays above **JOY** and lets
you evolve whenever you like. The same small button shows while the level is reached
but needs or bond are too low; tap it to see what is missing.

## Hardware

- Waveshare ESP32-S3-Touch-AMOLED-1.75 Standard or `-G`
- round 466×466 CO5300 AMOLED and CST9217 touch
- 16 MB flash with OPI PSRAM
- microSD, PCF85063 RTC, AXP2101 power management
- QMI8658 IMU and ES8311 audio codec

The `-B` model's supplied protective case does not fit the linked Pokéball case;
the separate `1.75C` is a different board.

## Repository map

| Folder | Contents |
| --- | --- |
| [firmware](firmware/) | Arduino entry point, game logic, battles, catalog, languages, hardware, UI, PvP and diagnostics |
| [tools](tools/) | Build scripts, generators and compressed regional assets |
| [web](web/) | Installer, manifests and firmware images |
| [tests](tests/) | Native tests, device stubs and browser protocol tests |
| [docs](docs/) | [World roadmap for Claude Code (PL)](docs/TamaPoke-World-PLAN-Claude-Code.md), game reference, screen previews and [development history](docs/history/) |

## Build from source

Use Arduino CLI with ESP32 core 3.3.10, GFX Library for Arduino 1.6.7, SensorLib 0.4.1 and XPowersLib 0.3.3. Run from the repository root with Python 3 and Bash.

```bash
bash tools/build_world.sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory web
```

Open [index.html](http://127.0.0.1:8000/index.html). The build uses the existing first 395 local IDs and the compressed regional assets in `tools/assets/world`. It generates the embedded graphics in a temporary directory, validates the firmware and writes the five installer parts under `web/firmware`. The checked-in installer parts are ready to use without compiling.

## Tests

```bash
make -C tests clean
make -C tests test
git diff --check
```

## Credits and license

This is a personal, non-commercial fan project and is not affiliated with or
endorsed by Nintendo, Game Freak or The Pokémon Company.

- Original project: [socquique/TamaPoke](https://github.com/socquique/TamaPoke)
- Expanded fork and installer: [ShadowEnemyx/TamaPoke](https://github.com/ShadowEnemyx/TamaPoke)
- Animated pixel art: [PMD SpriteCollab](https://github.com/PMDCollab/SpriteCollab), CC BY-NC 4.0
- 3D Pokéball case/remix: [MakerWorld](https://makerworld.com/es/models/2937822-tamapoke-a-pokemon-pokeball-tamagotchi), CC BY-NC-SA
- Source code: [MIT](LICENSE)

See [CREDITS.md](CREDITS.md) for complete attribution.
