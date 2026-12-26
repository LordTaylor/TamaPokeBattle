# TamaPoke development progress

Stand: 2026-12-23

## World edition

- Public release `1.51.0-east-blue`, built with `tools/build_world.sh` and served from `web/pages/` at
  <https://lordtaylor.github.io/TamaPokeBattle/>.
- 1.51.0: the big evolution question appears once per form, then a small EVO button stays; the refusal is kept in bit 7 of the slot flags and cleared by a trade.
- 1.50.0: neglected creatures no longer leave on one tap, Polish texts use Polish letters; East Blue has its own sleep, eat and hurt clips, at home and in battle. The frames are in `tools/assets/east_care/`; the app grows by about 20 KB and the graphics partition does not change.
- 1.49.0: battles and throws cost energy, and legendaries are rare; every battle shows blows and hits; East Blue joins PvP, raids, trades and radio chess (PvP protocol 6, party version 2).
- 1.48.0: a Very easy chess level for beginners; chess has its own menu and remembers its level separately.
- 1.47.0: chess for two boards over radio, and an Update button on the page that never erases the save.
- 1.46.0: chess, River Rush and Endless rounds; league and raid rewards wait for room in the bag, a catch is saved at once, and a clock set back keeps the steps.
- 1.45.1: time stands still on the starter picker, so a new game always gives the chosen starter at level 1.
- Wild Run, Berry Rain and Egg Guard replace the first three games. Five games offer three difficulties with three lives each. The new food menu keeps berries on page two.
- Box opens individual storage. Use From team to deposit a reserve, To team to withdraw one and Species to see the catch register.
- East Blue comes after Paldea. Seven companions and three Chopper evolutions use IDs 985–994. The Pokédex counts them (994 entries) and keeps their marks in the optional save key `dexeb`; the 984-species bitmaps keep their size. The seven base characters are rare wild finds, and East Blue is a travel region.
- New since 1.37.2: Pokébox for 400 creatures, favourites, Dex filters, full TBK5 backup with restore and undo,
  daily microSD copies, regional travel, incubator, Kanto league, album and goals, accessories, raids, gifts and
  trading from the Pokébox. Accessories use the top four bits of `medals`; the 40-byte creature record is unchanged.
- The sections below describe the older Gen‑3 line.

## Current state

- Active branch: `local/full-gen3`; rollback tag: `local-before-gen3`.
- The tested Gen‑3 feature commit `da8bfa8` is already on `fork/main`.
- The hosted installer serves public Gen 3 `1.36.2` with #1–386.
- GitHub Pages is switched to the Gen‑3 installer and the matching GitHub release
  is published.
- Local debug build: `1.36.2-hoenn-walk-local` with `TAMAPOKE_LOCAL_TEST`
  (Hoenn walking expeditions, hardware-tested by the owner for several weeks; see
  `HOENN_WALK_LOCAL.md`).
- Public release: `1.36.2` with `TAMAPOKE_GEN3_RELEASE`, without local debug
  commands.

## Completed features

- Gen‑2 and Gen‑3 Dex data through #386, six languages, stats, types, rarity
  data, region/starter selection and evolution rules.
- Evolution requires strictly three of four care values above 40 and supports
  branch, bond, day/night and stat conditions.
- All normal and Shiny SpriteCollab files through #386 plus 386 thumbnails.
- Moving `@SE` attribution watermark.
- Persistent software step counter, top-left HUD and Steps/Trail card.
- Daily rewards at 500/2,000/5,000 steps, lifetime trail ranks, walking
  JOY/BOND rewards and capped Shiny/catch bonuses.
- Local browser controls for Pokémon, evolutions, battles and IMU/step
  diagnostics; no terminal is needed for the debug workflow.
- Gen‑3 build hardening: target-level evolution setup, Web Serial timeout and
  reconnect handling, Box list reuse and complete thumbnail validation.

## Sprite delivery

- `web/sprites.pak`: 503 entries for #1–251 including a 251-entry thumbnail file.
- `web/sprites-gen3-update.pak`: 271 entries for #252–386 including the complete
  386-entry thumbnail file.
- A complete Gen‑3 installation sends those two packages sequentially.
- `sprites-gen3-full.pak` was removed because it exceeded GitHub's 100-MB file
  limit and must not be referenced by current instructions.

## Installer paths

- `/web/index.html`: live/public Gen‑3 installer.
- `/web/dev.html`: local Gen‑3 debug installer with optional update/full choices.
- `/web/release-gen3.html`: local reference copy with one mandatory full sprite
  button and no debug controls.

## Historical milestones

- `local-before-full-gen2`: rollback before the full Gen‑2 work.
- `local-before-steps`: rollback before the walking system.
- `local-full-gen2-final`: completed Gen‑2 development snapshot.
- `local-full-gen2-final-1.35.3` / `v1.35.3`: stable public Gen‑2 installer.
- `local-before-gen3-bugfix-20260825`: snapshot before Gen‑3 hardening.

## Follow-up

- Monitor real installs and keep the two-step sprite warning prominent.
- Continue longer hardware soak tests for screen-off walking, rewards, six
  languages, touch edges and save retention.
