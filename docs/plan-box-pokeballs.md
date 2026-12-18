# Plan: drużyna pokébol i Pokebox (wersja 2, po review Opusa)

Status: PLAN PO REVIEW, WERSJA 2. Kodu jeszcze nie ruszałam. Wersja 1 miała 3 błędy krytyczne (K1–K3 niżej),
wszystkie poprawione w tej wersji. Jedna decyzja czeka na Jarka (sekcja „Do decyzji”).

## Decyzje Jarka (18.12.2026)

- Stworki poza aktywnym są **zamrożone** (nie głodnieją, nie starzeją się, nie uciekają).
- Drużyna: 1 aktywny + **5 pokébol**, sloty puste na starcie, wymiana przez ekran z 6 pokébolami.
- Duża kolekcja **Pokebox**: **400** miejsc, osobna rzecz od Pokédexu (dex = rejestr gatunków, Pokebox = osobniki).
- PvP używa tylko aktywnego stworka.
- Łapanie: pytanie przy **każdym** udanym złapaniu; stworek zawsze **Lv.1**, forma taka, jaką złapano; przy pełnej
  drużynie trafia od razu do Pokeboksu (pytanie „Zatrzymać?”); gdy pełny jest też Pokebox, tylko wpis do dexu + komunikat.
- Zwolnienie miejsca: tylko zwolnienie, bez nagrody. Dex zostaje.

## Nazewnictwo (poprawka W6)

W kodzie już jest strona karty „BOX” (`cardPage 3`, `boxPage`, `boxSort`, `S_BOX`: lista złapanych gatunków).
Żeby nie dublować pojęcia: w kodzie i w NVS drużyna to **`team`** (klucze `team0`..`team4`), kolekcja to **`pokebox`**.
Nazwy `box*` zostają dla istniejącej strony dexu. Krok 0 rozstrzyga, czy Pokebox zastępuje, czy rozszerza stronę BOX.

## Co jest dziś (sprawdzone w kodzie)

- Osobnik = pola `Pet` zapisywane w ~100 osobnych `prefs.put*` (`pet.cpp:1639-1737`). Pola **gracza** zostają
  globalne: dex, `streak`, `trainerStats`, `pvpHistory`, `pvpBadges`, kroki, `itemCounts`, rekordy minigier,
  `totalMedals`, daily goals (`dailyGoal*` i `itemCounts` są graczowe, nie osobnika), `expedition*`.
- Łapanie (`tryCatchWild`, `tryRespectCatchWild`, `TamaPoke.ino:3176-3196`) **tylko wpisuje gatunek do dexu**.
  To nowa funkcja. Sygnatury `tryCatch*` zostają bez zmian; tworzenie osobnika to osobna metoda (testy
  `tests/pet_tests.cpp:568-589, 967, 1132` się nie zepsują).
- `load()` rejestruje gatunek aktywnego w dexie przy każdym starcie (`pet.cpp:1884`) → patrz W2.
- Backup przeglądarkowy: `exportBackup`/`importBackup` (`pet.cpp:272-297`), limit 512 B w `web/installer-gen3.js`.

## Magazyny

| Poziom | Gdzie | Dlaczego |
|---|---|---|
| aktywny | NVS, jak dziś (+ nowy klucz `uid`) | bez zmian w istniejącym zapisie |
| drużyna (5) | NVS, `team0`..`team4` + dziennik `teamsw` | mały, NVS odporny na zanik zasilania |
| Pokebox (400) | partycja `ffat`, patrz „Do decyzji” | duży, rekordy stałej długości |

## PetSlot (jeden plik, poprawka W3)

`pet_slot.h`: `packed` struct + `static_assert(sizeof)` + pole wersji. Pola **osobnika** (zapisywane i odtwarzane):
`uid`, `speciesId`, `shiny`, `caughtFlag` (patrz W2), `ageMinutes`, `fullness/joy/energy/hygiene`, `poops`,
`weight`, `geneAtk/Def/Spe`, `trAtk/Def/Spe`, `careMistakes`, `bond`, `berryKnown`, `medals`, `nick[12]`.
Dodać do listy `lastPetInteractMinute`? Nie: zerowany w `restore()` jak w `hatch()` (`pet.cpp:797`).

**Nie trafia do slotu** (dziś nie jest zapisywane w NVS aktywnego, więc slot nie ma zapisywać więcej niż aktywny):
`goodTicks`, `neglectTicks`, `farDeclinedAge`, `mistakeCooldown`, `prevSpeciesId`, `careDeclined`.

`Pet::restore(const PetSlot&)` zeruje: `prevSpeciesId=-1`, `evoDeclinedLv/Age`, `farDeclinedAge`, `mistakeCooldown`,
`neglectTicks`, `goodTicks`, `lastPetInteractMinute`, `bondToday`, `walkJoyBank/BondBank`, `sleeping=false`,
`evolveUntil`, `eatUntil`, `heartUntil`, `newMedal`, `medalUntil`, `ceremony`, `pendingSave`.
Wspólna funkcja „świeży osobnik” (statystyki opieki + geny + trening + bond) używana przez `hatch()` i tworzenie
złapanego, z wstrzykiwanymi rzutami do testów (zasada jednego źródła; dziś rozsiane między `newEgg()` i `hatch()`).

## uid (poprawka K2)

- `uid` to pole `PetSlot` (w drużynie i w Pokeboksie) **oraz nowy klucz NVS `uid` dla aktywnego**.
- Nadawany: w `hatch()`, przy łapaniu, leniwie w `load()` dla starych zapisów (uid==0), w `importBackup`.
- Źródło: `esp_random()`, wartość różna od 0. **Nie licznik**: `WIPE` (`TamaPoke.ino:827`) czyści NVS, a Pokebox
  przeżywa `WIPE`; licznik zresetowany po `WIPE` kolidowałby z `uid` w Pokeboksie.
- Deduplikacja przy starcie bierze pod uwagę `uid` aktywnego, 5 slotów drużyny i Pokebox.
- Błąd zapisu FAT w trakcie sesji (nie zanik prądu) obsługujemy w runtime: transfer przerwany, źródło nienaruszone,
  toast z błędem. Nie czekamy do następnego startu.

## Wymiana aktywny ↔ slot drużyny (poprawka K1)

Wersja 1 gubiła stworka (zanik zasilania po zapisie slotu, a przed `boxsw`). Nowy protokół: **jeden atomowy dziennik**.

Klucz `teamsw`: blob `{wersja, i, A (PetSlot), P (PetSlot), crc}`. Kolejność (aktywny `A`, slot `i` = `P`):
1. `put teamsw` (zawiera i `A`, i `P`: od tej chwili oba są bezpieczne)
2. `put team{i} = A`
3. `restore(P)` + `Pet::save()`
4. `remove teamsw`

Odzyskiwanie w `begin()`: poprawny `teamsw` (crc OK) = powtórz kroki 2–4 (są idempotentne). Brak albo zły crc = nic
się nie stało, krok 1 się nie zdążył zapisać. `Pet::save()` to ~100 kluczy, więc przerwanie w kroku 3 daje aktywnego
złożonego z pól `A` i `P`; dziennik to naprawia, bo krok 3 jest powtarzany w całości.

## Transfer drużyna ↔ Pokebox

Dwa magazyny, więc dedup na `uid`:
- zapis w miejscu docelowym, dopiero potem kasowanie w źródle: zanik zasilania zostawia **duplikat, nigdy stratę**
- przy starcie jeśli `uid` jest w drużynie (lub jest aktywnym) i w Pokeboksie: **kasujemy kopię z Pokeboksu**
- Aktywny ↔ Pokebox tylko przez drużynę.
- Przy fallbacku do starszej generacji Pokeboksu ostatni transfer „do Pokeboksu” mógłby się cofnąć; źródło
  (slot drużyny) kasujemy **dopiero po weryfikacji, że rekord jest w obu generacjach**.

## Pokebox: miejsce zapisu (poprawka K3)

Fakty z review (zweryfikowane w `sdkconfig` core 3.3.10): `CONFIG_WL_SECTOR_SIZE=4096` (wear leveling bez kopii
zapasowej sektora), `CONFIG_FATFS_VOLUME_COUNT=2` (SD_MMC + FFat zajmują oba), `FATFS_IMMEDIATE_FSYNC` wyłączone.
Dwie generacje plików (`/pokebox.a`, `/pokebox.b`) dzielą tablicę FAT i sektor katalogu, więc **nie chronią**
metadanych: jeden zanik zasilania w złym momencie może zabić obie.

Do decyzji (rekomendacja: **opcja B**):
- **A. Pliki w FAT**, prealokowane, stałej długości, zapis tylko w miejscu (bez zmiany rozmiaru), `FFat.begin(false)`,
  znacznik NVS `pbinit` (format tylko przy pierwszym uruchomieniu; brak montowania przy obecnym znaczniku = błąd,
  tryb tylko do odczytu, bez formatu).
- **B. Surowy zapis A/B na partycji `ffat` przez `esp_partition_*`**: ok. 8 sektorów na generację, numer sekwencji
  i CRC w nagłówku, wybór „najwyższy poprawny numer sekwencji”. Bez FAT, WL, montowania i formatu. Minus: partycji
  `ffat` nie da się wtedy używać jako systemu plików (dziś i tak jest nieużywana).

Wspólne zasady: uszkodzony Pokebox **blokuje zapis** (łapanie do Pokeboksu zachowuje się jak przy pełnym, z
komunikatem), zamiast „pustego Pokeboksu” nadpisującego odzyskiwalne dane. Pokebox w RAM (400 × ~72 B ≈ 29 KB)
trzymany w PSRAM. Zapisy tylko przy transferze/łapaniu/zwolnieniu, nigdy cyklicznie. Pierwszy format/inicjalizacja:
zmierzyć czas na płytce. Późniejsze zadanie: kopia Pokeboksu na SD jako backup.

Instalator: manifesty (`web/manifest*.json`) mają 4 części (offsety 0, 0x8000, 0xE000, 0x10000), aplikacja kończy się
przed 0x310000, `ffat` zaczyna się od 0x610000: aktualizacja bez „Erase device” jej nie rusza. „Erase device” czyści
też `ffat` i NVS (opisać w dokumentacji i w UI).

## Dex i osobniki (poprawka W2)

`load()` rejestruje aktywnego w dexie przy każdym starcie (`pet.cpp:1884`), a `registerSpecies` zapisuje
`dexReg` i przy shiny `dexShinyReg` (`pet.cpp:366-372`). Złapany stworek, który raz był aktywny, stawałby się
„wyhodowanym”, co zmienia `registeredCount()` (losowanie jajek, `pet.cpp:335,343`) i `lineHasUnregistered`
(`pet.cpp:357`). **Decyzja w planie:** `PetSlot` ma flagę `caughtFlag`; `load()` i `restore()` **nie rejestrują**
osobników złapanych jako wyhodowanych (łapanie rejestruje przez `dexCaught`, jak dziś). Wyklute stworki rejestrują
się jak dotąd.

## Kiedy wymiana jest zablokowana (poprawka W4)

Aktywny to jajko · ceremonia (pożegnanie/ucieczka/wypuszczenie) · animacja ewolucji · wyprawa aktywna lub gotowa do
odbioru (`expedition*` są globalne, `pet.h:177-183`) · **dowolna aktywność PvP**: `pvpAppActive()`, stan sesji
inny niż idle, `pvpBattleActive` (lobby ogłasza profil z aktywnego, `pvp_host_pet.cpp:19-28`) · otwarty modal
(wybór gałęzi ewolucji, potwierdzenie pożegnania/wypuszczenia, klawiatura nicku) · walka z dzikim i ekran łapania ·
aktywny śpi (**decyzja UX do potwierdzenia: w nocy wymiana niemożliwa**). Wymiana na **pusty** slot jest zablokowana
(drużyna nie może zostać bez aktywnego). Powód blokady pokazuje toast.

## Zdobywanie osobników

- Tworzenie złapanego: osobna metoda `Pet`/`PetTeam` (sygnatury `tryCatch*` bez zmian). Zostają: +4 joy, +1 bond
  dla aktywnego z `tryCatchWild` (`pet.cpp:721-722`). Komenda debug `CAUGHT n` (`TamaPoke.ino:892`) nie tworzy osobnika.
- Zanik zasilania między udanym złapaniem a „TAK” = brak osobnika (akceptowalne).
- Niedostępny lub uszkodzony Pokebox = zachowanie jak przy pełnym.
- Medale (`totalMedals`): `checkMedals()` używa globalnych `streak` i `hoennSealMask` (`pet.cpp:476,480`), więc
  świeży aktywny od razu dostaje część medali i podbija `totalMedals` (pętla złap → wymień → zwolnij). Dziś
  `totalMedals` jest tylko w logu serial (`TamaPoke.ino:941`), waga niska; **zapisuję jako znane ograniczenie**.

## Backup i WIPE (poprawka W5)

- `importBackup` nadaje **nowy `uid`** i akceptujemy klon (polityka prosta i jawna); przywrócenie starego backupu może
  zduplikować stworka, który dziś leży w drużynie lub Pokeboksie. Opisać w dokumentacji.
- `WIPE` czyści NVS (drużynę i aktywnego), ale nie Pokebox. Dodać do `WIPE` także czyszczenie Pokeboksu (z logiem),
  albo jawnie opisać różnicę. Rekomendacja: `WIPE` czyści wszystko, bo to komenda testowa.
- Narzędzie web ma sztywny limit 512 B (`web/installer-gen3.js:248,265`). Rozszerzenie backupu o drużynę/Pokebox to
  osobne zadanie, które musi objąć też JS i podbić wersję formatu.

## UI (poprawka W6)

- Indeksy stron 7/8/9 są zaszyte w `TamaPoke.ino:530,572,575,602,649,1326,1328,4727,4762`. Nowe strony dopisujemy
  **na końcu (10, 11)**; `CARD_COUNT` 10 → 12 (kropki co 24 px = 264 px przy y=400, na okrągłym ekranie 466 px
  mieści się, ale sprawdzić na przed/po).
- Strona drużyny: 6 pokébol (aktywny wyróżniony, puste szare, zajęte z miniaturą gatunku; zastępcze znaczniki gdy
  brak SD). Strona Pokeboksu: lista z paginacją i sortowaniem po numerze dexu, dotyk = panel
  (DO DRUŻYNY / ZWOLNIJ).
- Teksty w 7 językach, ASCII, limity jak w `i18n.cpp`. Zmiana ekranu = przed/po (`ui-before-after`).

## Pliki

- nowe: `pet_slot.h`, `pet_team.h/.cpp` (drużyna + dziennik), `pokebox.h/.cpp` (kolekcja), `pokebox_store.h`
  (interfejs magazynu, implementacja produkcyjna i fake w pamięci z wstrzykiwaniem awarii do testów)
- zmienione: `pet.h/.cpp` (snapshot/restore, `uid`, wspólna funkcja świeżego osobnika), `TamaPoke.ino`
  (strony, hook łapania, `WIPE`), `i18n.cpp/.h`, `tests/Makefile` (`PET_TEST_OBJS`)
- stub `tests/stubs/Preferences.h` wymaga rozbudowy: wspólna przestrzeń kluczy między instancjami, licznik `put`,
  „zanik zasilania po N zapisach”

## Kroki i weryfikacja

0. Rozpoznanie: `NVSSTAT` na płytce (wolne miejsce w NVS), render `cardPage`, stan strony BOX, czas formatu/zapisu
   wybranego magazynu Pokeboksu, test montowania FFat obok SD_MMC (jeśli opcja A).
1. Etap 1, rdzeń: `PetSlot`, `uid`, drużyna w NVS, wymiana z dziennikiem `teamsw`, odzyskiwanie + testy natywne
   z przerwaniem po każdym `put` (`cd tests && make clean && make test`). Etap 1 da się wdrożyć bez Pokeboksu.
2. Tworzenie złapanego + pytanie + testy.
3. UI drużyny + teksty + przed/po.
4. Etap 2: magazyn Pokeboksu + transfer + dedup + testy awarii; UI Pokeboksu.
5. Build (`arduino-cli`, profil Gen-3 release, kopia w folderze `TamaPoke`) i test na płytce: wymiana, wyłączenie
   zasilania w trakcie, stary zapis, brak SD, uszkodzony magazyn.
6. Dokumentacja jednocześnie: `AI_HANDOFF.md`, `progress.md`, `README.md`, `web/README.md` (`PROJEKT_KONTEXT.md`,
   o którym mówi `AGENTS.md`, nie istnieje w repo: zgłosić Jarkowi).
7. Review Opusa po kodzie, poprawki, PR.

## Ryzyka

- Utrata/duplikacja stworka przy zaniku zasilania: dziennik `teamsw`, dedup po `uid`, testy przerwań po każdym `put`.
- Uszkodzenie Pokeboksu (400 stworków): magazyn A/B z CRC, blokada zapisu przy uszkodzeniu, backup na SD jako zadanie.
- Zgubione pole osobnika: jedna lista pól + test round-trip na wypełnionym `Pet`.
- Ukryty efekt w dexie: flaga `caughtFlag`, test losowania jajek.
- Rozjazd UI: strony 7/8/9 zaszyte w wielu miejscach, nowe na końcu.

## Rozstrzygnięte po review (Jarek, 18.12.2026)

1. Pokebox: **opcja B**, surowy zapis A/B na partycji `ffat` przez `esp_partition_*`, bez systemu plików.
2. **Etapami**: etap 1 = drużyna 5 pokébol w NVS (osobny PR), etap 2 = Pokebox (osobny PR).

## Do potwierdzenia

- Blokada wymiany podczas snu aktywnego (w nocy niemożliwa). Przyjęte domyślnie: **blokada zostaje**, bo to
  najbezpieczniejsze; zmiana to jedna linia w warunku blokady.

## Po review kodu (etap 1, rdzeń)

Poprawione: dex przy stanie pośrednim wymiany (`load()` nie rejestruje, gdy jest dziennik), sprawdzanie wyniku
zapisu dziennika i slotów (pełne NVS nic nie zmienia), deterministyczne wyjście z „nieznanego stanu” dziennika
(aktywny zostaje, A i P do wolnych slotów), odrzucanie kolizji `uid`, `newEgg()` zeruje `uid`/`caughtOrigin`,
dzienne limity gracza (`bondToday`, `walk*Bank`) nie są zerowane przez `restore()`, `Pet::storage()` zastąpione
`friend class PetTeam`, dziennik o nieznanej wersji/rozmiarze jest zostawiany (blokuje wymiany), nie kasowany.

Znane ograniczenia, świadomie zostawione:
- `restore()` zeruje odroczenia ewolucji i pożegnania (`evoDeclinedLv/Age`, `farDeclinedAge`): stworek, którego
  gracz celowo trzymał bez ewolucji, dostaje pytanie ponownie po wymianie. Slot nie ma na to miejsca (40 B);
  zmiana to `PET_SLOT_VERSION = 2`.
- `restore()` zeruje `neglectTicks`, więc wymiana zaniedbanego stworka resetuje licznik ucieczki. Licznik nie jest
  dziś zapisywany w NVS nawet dla aktywnego.
- `importBackup` ustawia `caughtOrigin = false` (kopia nie ma tego pola): złapany stworek po imporcie i restarcie
  wpisze się do dexu jako wyhodowany. Backup nie obejmuje drużyny.
- Downgrade firmware'u: stary `save()` nie zna `uid`/`orig`, więc stworek wykluty na starym firmware dziedziczy
  nieaktualne `orig`/`uid` po ponownym upgrade. Bez utraty danych.
- Przy podpinaniu w `TamaPoke.ino` wołać `team.begin()` zaraz po `pet.begin()` (przed `syncClock` i innymi `save()`).
- Wyniki `put*` w `Pet::save()` nadal nie są sprawdzane (poza dziennikiem i slotami drużyny).

## Po review integracji w grze (etap 1)

Poprawione: dialog decyzji/potwierdzenie otwarte dla starego stworka nie może zadziałać na nowym (po wymianie
zerujemy `choiceKind`, `confirmUntil`, `feedMenuUntil`, `petEventUntil`, `wildPromptUntil`; `busy` liczy te stany
oraz `pvpAppRadioOn()`, `kbOpen`, `battleOpen`; swipe w górę i HUD wyprawy/kroków nie otwierają karty przy
otwartym dialogu), komunikat o drużynie nie nachodzi na linię obrażeń, nagroda nie nachodzi na wynik łapania,
brak informacji przy nieudanym zapisie slotu, jedno źródło wzoru na poziom (`levelForAgeMinutes`), nick w pytaniu
o zwolnienie, komunikat przy nieudanym zwolnieniu.

Nadal otwarte:
- `Pet::startFarewell()` nie sprawdza `canFarewellNow()` (istniejące zachowanie): dialog pożegnania może zostać
  potwierdzony, gdy stan już się zmienił. Poza zakresem tego PR.
- brak porównania przed/po (`ui-before-after`) i testu ekranu na płytce poza uruchomieniem;
- `AI_HANDOFF.md`, `progress.md`, `README.md`, `web/README.md` nieaktualizowane (krok 6);
- `CARD_COUNT` wynosi teraz 11; Pokebox (etap 2) podbije go do 12.
