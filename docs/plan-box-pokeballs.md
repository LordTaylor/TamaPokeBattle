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

# Etap 2: Pokebox (wersja 3 planu)

Status: PLAN PRZED KODEM, do review Opusa. Zakres: magazyn 400 osobników (opcja B), transfer drużyna ↔ Pokebox,
dedup po `uid`, strona UI. Etap 1 (drużyna, `teamsw`) jest w main.

## Rozpoznanie (krok 0)

- Płytka Jarka (`1.37.2-world`, tylko komendy odczytu): save wczytany, drużyna 2/5, wolny stos 258 KB.
  `NVSSTAT` nie istnieje w publicznym buildzie (diagnostyka), więc wolnego miejsca w NVS nie zmierzyłam i nie
  będę budować na nim: Pokebox w ogóle nie używa NVS.
- Partycje (`app3M_fat9M_16MB`): `nvs` 0x9000/20 KB, `app0` 0x10000/3 MB, `app1` 0x310000/3 MB,
  `ffat` **0x610000, 0x9E0000 (ok. 10,1 MB)**, `coredump` 0xFF0000. Firmware nigdzie nie montuje FFat
  (grep `FFat|esp_partition` w `firmware/`: brak), więc `ffat` jest wolna.
- RAM: `PetSlot` ma **40 B**, nie 72 B (plan v1/v2 liczył za dużo). 400 × 40 = **16 000 B**, razem z nagłówkiem
  16 016 B = 4 sektory po 4 KB. Kopia w RAM to 16 KB statycznie (nie PSRAM: nie ma sensu przy tej wielkości).
- Czasy flash (z noty układu, nie zmierzone): kasowanie sektora zwykle ~45 ms (maks. ~400 ms), zapis strony 256 B
  <1 ms. Zapis generacji = 4 sektory ≈ 0,2 s typowo. Pomiar na płytce wymaga zgody (wgranie aplikacji): opisany
  w „Test na płytce”.

## Magazyn: dwie generacje, surowy flash

- Dwie generacje po 4 sektory (`PBX_GEN_BYTES = 0x4000`) na początku partycji `ffat`: gen 0 = offset 0,
  gen 1 = offset 0x4000. Reszta partycji nietknięta.
- Układ generacji: `[0..16)` nagłówek `{magic 'PBX1', version, seq u32, count u16, crc u32}`, `[16..16016)` 400 rekordów
  `PetSlot` po 40 B (puste = zera). CRC (FNV z `pet_slot.h`) obejmuje całą ładunkową część + pola nagłówka.
- **Zapis**: zmiana w RAM → wybór generacji niebędącej obecnie zwycięską → kasowanie 4 sektorów → zapis rekordów →
  zapis nagłówka **na końcu** (nagłówek poprawny = całość zapisana) → odczyt zwrotny i weryfikacja CRC → dopiero wtedy
  zmiana uznana (`seq+1`, zamiana generacji). Błąd na dowolnym kroku: zmiana w RAM cofnięta, stan na flash bez zmian
  (poprzednia generacja nietknięta).
- **Odczyt przy starcie**: obie generacje; poprawna = magic + wersja + CRC; wygrywa większy `seq`.
  Stany: `PBX_OK` (≥1 poprawna), `PBX_BLANK` (obie z nagłówkiem samych 0xFF: świeża partycja → pusty Pokebox, zapis dozwolony),
  `PBX_CORRUPT` (jakikolwiek nagłówek z magic, ale żadna generacja poprawna → **zapis zablokowany**, nic nie nadpisujemy),
  `PBX_FOREIGN` (nagłówek nie jest ani 0xFF, ani magic: partycja ma cudze dane, np. FAT; **zapis zablokowany**),
  `PBX_NOPART` (brak partycji `ffat`: zapis zablokowany).
- Zużycie: każdy transfer to jeden zapis, generacje na przemian: przy 100 tys. cykli kasowania sektora to rząd 200 tys.
  transferów na generację. Nieistotne dla gry.
- Rekord po wczytaniu przechodzi `slotValid()`; zły rekord jest pomijany (log), reszta zostaje.

## Abstrakcja i testy

- `pokebox_store.h`: interfejs `PokeboxFlash` (`size()`, `read`, `eraseGen`, `write`). Produkcja: `esp_partition_*`
  (`pokebox_flash_esp.cpp`, tylko ESP). Test: `FakeFlash` w pamięci z modelem NOR (zapis tylko 1→0, kasowanie do 0xFF),
  wstrzyknięciem awarii „po N operacjach” z **rwanym zapisem** (część bajtów zapisana) oraz błędem odczytu/zapisu/kasowania.
- `pokebox.h/.cpp`: klasa `Pokebox` (jedna klasa na plik): `begin()`, `state()`, `writable()`, `count()`, `at(i)`,
  `find(uid)`, `add(slot)` (pierwszy wolny indeks), `removeAt(i)`, `clear()` (dla `WIPE`), `dedup(...)`.

## Transfer (zachowuje reguły planu v2)

- **Wsadź** (team i → Pokebox): wymagane `writable()`, wolne miejsce, brak `uid` w Pokeboksie. Kolejność:
  `box.add(slot)` (zapis + weryfikacja) → `team.release(i)`. Zanik zasilania pomiędzy = duplikat, nigdy strata.
  Jeśli `release` się nie powiedzie, `box.removeAt` cofa wstawienie (zostaje w drużynie).
- **Wyjmij** (Pokebox i → wolny slot drużyny): `team.put(slot)` → `box.removeAt(i)`. Zanik między = duplikat.
  Jeśli usunięcie z Pokeboksu się nie uda, stworek jest w drużynie, a w Pokeboksie zostaje kopia (zostanie
  usunięta przy starcie przez dedup; w runtime toast ostrzegawczy, bez utraty).
- **Dedup przy starcie** (po `petTeam.begin()`): każdy rekord Pokeboksu, którego `uid` jest u aktywnego albo w drużynie,
  usuwamy, **jednym zapisem** generacji. Nigdy odwrotnie (drużyna jest źródłem prawdy, bo wymiana aktywnego
  idzie przez dziennik).
- Aktywny ↔ Pokebox tylko przez drużynę. Blokada wymiany ma sens tylko dla aktywnego, transfer drużyna ↔ Pokebox
  nie rusza aktywnego, więc nie podlega `SwapBlock` (blokuje go `journalPending()` i `exchangeGame.pending()`).
- Zamrożenie: osobniki w Pokeboksie są rekordami, nie `Pet`, więc nic ich nie tyka.

## Łapanie

Zmiana względem etapu 1: pełna drużyna → złapany idzie do Pokeboksu (pytanie „Zatrzymać?” bez zmian). Brak miejsca
w obu albo Pokebox zablokowany (`!writable()`) → tylko dex + komunikat (jak dziś przy pełnej drużynie).

## WIPE

`factoryReset()` czyści NVS; dodaję `pokebox.clear()` (zapis pustej generacji) w komendzie `WIPE`, żeby po wipe nie
wracały stwory. Przy blokadzie (CORRUPT/FOREIGN) `WIPE` Pokeboksu nie rusza i loguje to.

## UI

- Nowa strona karty **11** (`CARD_COUNT` 11 → 12): „Pokebox n/400”, 5 wierszy na stronę (`balls::entry`), paginacja
  `<` `>`, sortowanie po numerze dexu (stabilnie po `uid`), dotknięcie wiersza = zaznaczenie, przycisk **Wyjmij**
  (aktywny tylko przy wolnej kulce) i **Zwolnij** (potwierdzenie). **Wsadź**: na stronie drużyny (kulka zaznaczona),
  przycisk „Do Pokeboksu” zastępuje „Wypuść”? Nie: dochodzi czwarty mały przycisk; do ustalenia na przed/po.
- Stany błędu: `CORRUPT/FOREIGN/NOPART` → strona pokazuje komunikat, akcje wyłączone.
- Teksty w 7 językach w `i18n.cpp`, test i18n musi przejść. Przed/po ekranu.

## Testy natywne (nowe, tylko pamięć)

1. round-trip: wypełniony Pokebox 400, restart, wszystkie pola identyczne;
2. awaria po każdej operacji flash (`erase`, `write`, `write` nagłówka) przy `add`: po restarcie stan = przed albo po, nigdy nic pośredniego;
3. rwany zapis nagłówka: generacja odrzucona, poprzednia wygrywa;
4. uszkodzenie jednego bajtu w zwycięskiej generacji: fallback na poprzednią; w obu: `CORRUPT`, zapis zablokowany, dane nietknięte;
5. `BLANK` vs `FOREIGN`;
6. dedup: duplikat po awarii `Wsadź` i `Wyjmij`, jedna zmiana flash;
7. transfer end-to-end z `PetTeam` i stubem NVS: przerwanie po każdym zapisie (NVS i flash), stan końcowy zawsze bez straty (suma uid zachowana);
8. pełny Pokebox, `uid` zduplikowany, błąd zapisu (`failWrites`), cofnięcie w RAM.

## Ryzyka etapu 2

- Zapis 4 sektorów blokuje loop ~0,2–0,5 s (cache flash wyłączony na czas kasowania; ESP-NOW/PvP zablokowane
  przez transfer, który jest akcją gracza): transfer odrzucany w PvP (`pvpAppActive()`).
- Brak backupu Pokeboksu poza urządzeniem (zadanie późniejsze: kopia na SD). „Erase device” w instalatorze
  kasuje też Pokebox: opisać w UI/README (bez zmian w `web/`, poza zakresem).
- Test na płytce (zasilanie wyłączone w trakcie zapisu) tylko za zgodą Jarka.

## Etap 2: zmiany po review Opusa (planu)

Review planu v3 znalazło 3 blokery i kilka uwag ważnych. Wynik i co z tym zrobiłam:

- **FOREIGN/CORRUPT po przerwanym pierwszym zapisie blokowały na stałe.** Dodany marker `init` w osobnej przestrzeni NVS
  (`pokebox`): ustawiany po pierwszej poprawnej generacji. Bez markera wszystko, co nie jest poprawną generacją
  (stare dane w `ffat`, ślady przerwanego pierwszego zapisu), to `BLANK` i jest inicjalizowane przy pierwszym zapisie.
  Z markerem brak poprawnej generacji = `CORRUPT`/`FOREIGN`, zapis zablokowany; wyjście: `WIPE` (jawny format).
  Nowy stan `PBX_NEWER` (nasz magic, nieznana wersja = nowszy firmware): zawsze zablokowany, `format()` odmawia.
- **Ciche kasowanie rekordów niepoprawnych.** RAM trzyma surowy obraz; rekord niepusty, ale niepoprawny (`petSlotValid`),
  zajmuje miejsce, jest ukryty i przepisywany bajt w bajt.
- **Rozjazd RAM/flash po błędzie po zapisie nagłówka.** Po nieudanym zapisie lub weryfikacji nowy nagłówek jest
  unieważniany (zapis zer, NOR pozwala 1→0), klasa `G_INVALIDATED` jest traktowana jak pusta; remis `seq` wygrywa niższa generacja.
- Transfer po `uid`, nie po indeksie widoku. Transfery odmawiają przy trwającym trade/PvP/dzienniku (`TR_BUSY`).
  `stow/take/release` oraz tapnięcie na stronie drużyny najpierw usuwają duplikaty (`reconcile`), więc klon po nieudanym
  `removeUid` nie przeżyje wymiany ani zwolnienia. Łapanie: unikalny `uid` także względem Pokeboksu, pełna drużyna → Pokebox
  (dopuszczone też przy `journalPending`, bo Pokebox nie dotyka slotów drużyny).
- `WIPE`: `pokebox.format()` przed `factoryReset()`.
- Znane ograniczenia: zapis blokuje pętlę do ~1,6 s w najgorszym przypadku (4 sektory × maks. 400 ms; `lockTouchBrief(400)`);
  brak backupu Pokeboksu poza urządzeniem; tabela partycji jest częścią formatu (zmiana offsetu `ffat` = utrata Pokeboksu);
  `CORRUPT` z markerem nie ma ścieżki ratunkowej poza `WIPE`; `Trade::receive` nie zna Pokeboksu (klon usuwa dedup).
- Pamięć: 16 KB statycznie (nie PSRAM): `PetSlot` ma 40 B, nie 72 B.

## Etap 2: po review kodu (Opus)

Poprawione: `PBX_NEWER` także gdy obok poprawnej generacji leży generacja nowszego formatu (downgrade nie skasuje
nowszych danych); błąd odczytu flash przy starcie blokuje zapis do restartu (nie cofa stanu do starszej generacji);
nieudany dedup przeładowuje RAM z flash (duplikaty są widoczne i ponawiane przy kolejnej akcji); bufor widoku
Pokeboksu statyczny (nie na stosie pętli); zablokowany Pokebox nie pokazuje „pusty”; nick rekordów niepoprawnych nie jest
modyfikowany; `release` duplikatu zwraca `TR_BAD_INDEX`; `LEFT_COPY` pokazuje „wyjęto”; `lockTouchBrief` 1,8 s.
Testy: zawinięcie `seq` naprawdę sprawdzone, nowsza generacja, błąd odczytu, cofnięcie `stow` po nieudanym `release`.
Znane, świadomie zostawione: brak fallbacku do Pokeboksu, gdy `put` do drużyny zawiedzie na NVS; `Trade::receive` i
wyklucie nie sprawdzają `uid` w Pokeboksie (kolizja ~400/2^32, wtedy dedup usuwa mieszkańca Pokeboksu); `WIPE` po
nieudanym formacie Pokeboksu loguje „skipped”, ale kasuje NVS; w trybie „Wsadź” bez zaznaczenia widać aktywnego.
Nie zrobione: test na płytce (wymaga zgody), przed/po z prawdziwym ekranem (mockup natywny z tych samych funkcji
rysujących), aktualizacja `AI_HANDOFF.md`/`README.md` (bez zmian wersji firmware).
