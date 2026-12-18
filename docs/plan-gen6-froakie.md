# Plan: linia Froakie / Frogadier / Greninja (gen 6)

Status: zmergowane (PR #15, dex 387-395, backup v3, PVP proto 4). Plan poniżej jest zapisem decyzji;
rozmiary bitmap i wersja protokołu w sekcji ryzyk zostały skorygowane w dodatku Kalos.

## Cel

Dodać do gry trzy gatunki: Froakie, Frogadier, Greninja (woda; Greninja woda/mrok),
żeby dało się je wyhodować, ewoluować, złapać, wpisać do Pokedexu i użyć w PvP.
Sprite'y już są: `tools/sdcard/gen6/p656|657|658.bin` i `ps…` (z PMD SpriteCollab).
Ash-Greninja i Mega Greninja nie mają jeszcze sprite'ów w PMD (404), więc poza zakresem.

## Co z tego wynika w kodzie

Firmware indeksuje gatunki numerem dex 1..`DEX_COUNT` (386), bez dziur:
tablice `DEX_TBL`, `DEX_NAMES` (6 języków), bitmapy Pokedexu, miniatury, nazwy plików
`/mons/pNNN.bin`, limit w protokole PvP (`PVP_DEX_MAX`).

### Decyzja 1: numeracja

- **A (rekomendowana): lokalne id 387, 388, 389** (Froakie, Frogadier, Greninja).
  Plik sprite'a to `p387.bin` (z PMD 656) itd. Tabele zostają ciągłe, zmiana jest mała,
  a pierwsze 386 wpisów się nie zmienia.
- B: prawdziwe numery 656–658. Wymaga 270 pustych wpisów w każdej tabeli, miniatur
  i bitmap. Marnuje pamięć i komplikuje losowanie z puli. Odradzam.

### Zmiany przy opcji A

1. `tools/dex_data.py`: wpisy 387–389, typy, rzadkość (Froakie `RARE`), reguły ewolucji
   (Froakie lv16 -> Frogadier, Frogadier lv36 -> Greninja), nazwy lokalne, statystyki
   w `tools/dex_stats.py` (HP/Atk/Def/Spe: 41/56/40/71, 54/63/52/97, 72/95/67/122).
2. `tools/gen_dex.py` -> regeneracja `dex.h` (`DEX_COUNT 389`).
3. `tools/pack_pmd.py`: mapowanie 387->656, 388->657, 389->658 przy pakowaniu.
4. `tools/make_thumbs.py`: indeks miniatur 389 wpisów.
5. `species_chirp.cpp` / audio: sprawdzić, czy chirp zależy od numeru.
6. `pet.cpp`: progi kolekcji (`GOALS` kończy się na 386), `pet.cpp:645` zwraca 386.
7. Teksty pomocy w `TamaPoke.ino` ("…/300/386: ramki") w 7 językach.
8. Testy `tests/` (m.in. `pet_tests.cpp:1047`, `pvp_tests.cpp:15`) i nowe testy ewolucji.

### Ryzyka (do świadomej decyzji)

- **Save / NVS.** `DEX_BITMAP_BYTES` rośnie z 49 do 50 bajtów (389 bitów). Odczyt z NVS
  toleruje krótszy zapis (`loadDexBitmap`), więc zwykły save przeżyje. `PetBackup`
  ma sztywny rozmiar i `BACKUP_VERSION = 2`: stare kopie zapasowe zostaną odrzucone,
  chyba że dodamy migrację. Trzeba to zdecydować i przetestować na kopii save'a.
- **PvP.** `PVP_DEX_MAX = 386` jest limitem w protokole, a `pvp_validator.cpp` wymusza
  `PVP_DEX_MAX == DEX_COUNT`. Podbicie do 389 oznacza nową wersję protokołu
  (`PVP_PROTO_VERSION`, `PVP_RULES_VERSION`, assert w `pvp_versions.h`). Starsze
  firmware nie połączy się z nowym.
- **Paczki i instalator.** Skrypty `build_web_gen3.sh` i `build_web_local.sh` twardo
  wymagają `DEX_COUNT 386`, 503/271 plików i 386 miniatur. Trzeba je zmienić razem
  z walidatorem. Nowe sprite'y: ok. 0,7 MB (6 plików). Miniatury się zmieniają, więc
  `sprites-gen3-update.pak` trzeba przebudować.
- **Hardware.** Native testy nie zastąpią próby na urządzeniu: wyświetlanie sprite'ów,
  ewolucja, Pokedex, PvP, zachowanie save'a po aktualizacji firmware.

### Decyzja 2: gdzie dodać pliki

Do `sprites-gen3-update.pak` (AGENTS.md wymaga tylko dwóch paczek), razem z nowymi
miniaturami. Alternatywa: trzecia paczka, ale to zmienia flow instalacji.

## Kolejność prac

1. Dane (`dex_data`, `dex_stats`, `gen_dex`) + testy jednostkowe ewolucji i statystyk.
2. Sprite'y i miniatury (`pack_pmd`, `make_thumbs`), przebudowa paczek.
3. Progi kolekcji, teksty pomocy, chirp.
4. PvP (wersja protokołu) i skrypty budujące.
5. `cd tests && make clean && make test`, `bash tools/build_web.sh --check` itd.
6. Review (Opus), potem próba na urządzeniu.

## Czego nie robię bez zgody

Nie pushuję, nie releasuję, nie zmieniam publicznego instalatora (`web/index.html`,
`web/manifest.json`). Praca idzie na lokalnym kandydacie.

## Dodatek: region Kalos (3 startery)

Status: zmergowane (PR #15). Korekta do wcześniejszej sekcji ryzyk:
przy 389 gatunkach `DEX_BITMAP_BYTES` zostało 49 (dzielenie całkowite), więc backupy
nie były dotknięte. Przy 395 gatunkach wynosi 50, więc backupy **będą** dotknięte.

### Zakres

- Gatunki (ids lokalne, sprite'y PMD): Froakie 387-389 (są) = PMD 656-658,
  Chespin 390-392 = PMD 650-652, Fennekin 393-395 = PMD 653-655. Sprite'y wszystkich
  sześciu PMD ma (normal + shiny, sprawdzone).
- Region Kalos = ids 387-395. W galerii jako piąta zakładka regionu (po HOENN);
  Hoenn dostaje górną granicę 386 (dziś pokazuje wszystko od 252).
- Wybór startera przy pierwszym uruchomieniu: czwarty wiersz regionu "Kalos" ->
  Chespin / Fennekin / Froakie (`STARTER_DEX`, `STARTER_REGION_LABELS`).
- Dane: statystyki, typy i poziomy ewolucji z PokeAPI (Chesnaught trawa/walka,
  Delphox ogień/psychika), nazwy w 6 językach (ASCII), rzadkość bazowych `RARE`.
- i18n: nowy napis regionu Kalos (rangi/zakładka) we wszystkich 7 językach,
  test `i18n_tests` liczy napisy.
- PvP: `PVP_DEX_MAX` 395. Protokół poszedł na wersję 4 (na `main` wersja 3 oznaczała ataki typów);
  płytka z buildem 389 dostałaby wtedy czytelny błąd niezgodności wersji.
- Miniatury 395, `pack_bundle.py` zakres 252..395.

### Decyzja: format backupu

`PetBackup` rośnie o 3 bajty (trzy bitmapy po 50 zamiast 49). Rekomenduję
`BACKUP_VERSION` 3 i import starych v1/v2 z rozszerzeniem bitmap zerem (analogicznie
do istniejącej obsługi `expeditionSite`), plus test na prawdziwym starym blobie
(dotychczasowy test legacy buduje "stary" blob z nowego układu i tego nie wykryłby).
Alternatywa bez migracji: stare kopie przestają działać. Odradzam.

### UI

- Wybór regionu startera: 4 wiersze po 70 px z odstępem 8 px od y=110 kończą się
  na y=414, mieści się na ekranie.
- Pasek regionów galerii: 5 zakładek zamiast 4, węższe (ok. 62 px), trzeba
  poprawić hit-test (`(x - 73) / 80`). Pasek filtrów pod spodem zostaje na 4.
- Wszystko do obejrzenia na urządzeniu.
