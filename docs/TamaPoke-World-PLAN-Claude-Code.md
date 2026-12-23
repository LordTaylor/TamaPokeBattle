# TamaPoke World • Plan dla Claude Code

**Projekt** [LordTaylor/TamaPokeBattle](https://github.com/LordTaylor/TamaPokeBattle) · **zakres** od 1.38.0 do 1.42.0 · **język planu** polski

## Stan po wydaniu 1.42.0 (23.12.2026)

Etapy 1.38–1.42 są w jednym wydaniu `1.42.0-world`. Listy zadań niżej opisują plan sprzed realizacji. O tym, co działa, decydują ta sekcja, kod i testy.

**Zrobione:** pełna kopia z przywracaniem i cofnięciem (strona, USB, microSD), grafiki poza aplikacją, podróże, pogoda, inkubator, kule i seria Shiny, liga Kanto, album z celami, dodatki, rajdy, prezenty i wymiana z Pokéboxa.

**Zmienione względem planu:**

- Nie ma `PetSlot v2`. Dodatek mieści się w wolnych bitach pola medali, a kolejność zdobycia wynika z kolejności rekordów w Pokéboxie. Zapis stworka nadal ma 40 bajtów, więc migracja nie jest potrzebna.
- Odpadły data złapania i odłożona ewolucja zapisywane osobno dla każdego stworka.
- Siła rywali w lidze i bossa w rajdzie zależy od siły gracza. Przy stałych poziomach słabszy starter nie mógł wygrać.
- Liga obejmuje tylko Kanto. Kolejne krainy wymagają osobnego sprawdzenia balansu.
- Prezent to jedna paczka dziennie, która nie zabiera niczego z plecaka. Przekazywania posiadanych przedmiotów nie ma.
- Przerwanego rajdu nie da się wznowić. Kończy się bez kary.

**Zmierzone:** aplikacja 1 766 976 B (56,2% partycji), przywrócenie zwykłej gry ok. 3,5 s, przy 400 stworkach ok. 6 s, 16 przywróceń przerwanych losowym resetem bez mieszanki stanów.

**Do sprawdzenia na sprzęcie:** rajd, prezent i wymiana z Pokéboxa na dwóch płytkach przez radio, odcięcie zasilania w trakcie zapisu, przytrzymanie prawdziwym palcem, zużycie baterii.

## Stan prac po scaleniu PR #25

Punkt odniesienia to [main po PR #25](https://github.com/LordTaylor/TamaPokeBattle/commit/1b81e6b). Poniższe podsumowanie ma pierwszeństwo przed historycznymi opisami i listami zadań. Numery 1.38–1.42 oznaczają etapy prac nad jednym wydaniem.

- **Scalone** — [Pokébox na 400 osobników](https://github.com/LordTaylor/TamaPokeBattle/pull/21), [indeks i filtry Pokédexu](https://github.com/LordTaylor/TamaPokeBattle/pull/22), [ochrona kolekcji](https://github.com/LordTaylor/TamaPokeBattle/pull/23), [format TBK5](https://github.com/LordTaylor/TamaPokeBattle/pull/24) oraz [przywracanie, cofanie i obsługa USB](https://github.com/LordTaylor/TamaPokeBattle/pull/25).
- **Do weryfikacji** — porównaj kryteria odbioru z testami już wykonanymi w PR-ach. Rozróżnij restart przez USB od fizycznego zaniku zasilania. Użyj danych próbnych.
- **Kolejny krok** — sprawdź stan prac nad pomiarami i pamięcią w 1.39. Przyciski kopii i przywracania w przeglądarce pozostają do wykonania na etapie strony.
- **Publikacja** — ostatnie wydanie w chwili tego audytu to 1.37.2-world. Przed kontynuacją sprawdź osobno aktualny kod, wydanie i instalator.

## Jak zacząć

Jarek może wkleić do Claude Code poniższe polecenie z katalogu repozytorium. Cały kontekst potrzebny do rozpoczęcia pracy jest w tym pliku.

> Przeczytaj w całości docs/TamaPoke-World-PLAN-Claude-Code.md oraz instrukcje repozytorium. Pracuj ze mną po polsku. Zacznij od audytu 0 i pierwszego niezrealizowanego zadania 1.38. Uwzględnij aktualny stan GitHuba. Realizuj i testuj kolejne małe zmiany w ramach tej wersji, zapisując wyniki i pozostałe ryzyka. Przy blokadzie sprzętowej kontynuuj niezależne testy na komputerze. Nie kasuj danych, nie wgrywaj firmware, nie publikuj ani nie scalaj zmian bez mojego wyraźnego zlecenia. Po przygotowaniu wersji podaj wyniki, pozostałe testy i następne zadanie.

Jeśli plik leży gdzie indziej, podaj jego pełną ścieżkę. Samo otrzymanie planu nie zleca wykonania wszystkich pięciu etapów jednocześnie. Wersje, progi, koszty, mechaniki i podział prac poniżej są propozycjami do sprawdzenia. Jeżeli dana funkcja już istnieje, zweryfikuj jej działanie i uzupełnij wyłącznie braki.

## Cel gry

Dziecko wybiera towarzysza, opiekuje się nim, idzie na spacer z wygaszonym ekranem, spotyka i łapie stworki, buduje kolekcję, walczy oraz bezpiecznie wymienia się ze znajomym. Podstawowa gra działa offline, na jednej płytce i bez karty microSD. Druga płytka rozszerza zabawę. Nie wymagaj telefonu, konta, lokalizacji GPS ani serwera do gry.

**Najważniejsza zasada** — żaden stworek nie może zniknąć wskutek nieudanego zapisu, pełnej pamięci, utraty łączności, aktualizacji lub przerwania operacji. Po restarcie użytkownik musi widzieć wynik albo bezpieczną drogę wznowienia.

## 0. Punkt wyjścia i audyt

Stan zweryfikowany podczas pisania planu. Przed rozpoczęciem odśwież go.

| Element | Stan |
| --- | --- |
| Repozytorium | [LordTaylor/TamaPokeBattle](https://github.com/LordTaylor/TamaPokeBattle) |
| [Wydanie](https://github.com/LordTaylor/TamaPokeBattle/releases/tag/v1.37.2-world) | `v1.37.2-world`, commit `459662e`. Angielski dla nowych gier, siedem języków. |
| [Instalator GitHub Pages](https://lordtaylor.github.io/TamaPokeBattle/) | Udostępnia 1.37.2-world. Weryfikuj manifest i zawartość aplikacji, numer w źródłach nie potwierdza publikacji. |
| [PR #19](https://github.com/LordTaylor/TamaPokeBattle/pull/19) | Scalone. Katalogi firmware i instalator Pages. |
| [PR #20](https://github.com/LordTaylor/TamaPokeBattle/pull/20) | Scalone, `origin/main` na `6dc70ea`. Usunięcie pożegnania i wypuszczanie z profilu. Brakuje w publicznym firmware 1.37.2. |
| [PR #21](https://github.com/LordTaylor/TamaPokeBattle/pull/21) | Scalony, ostatni commit gałęzi `a5373e1`. Zawiera Pokébox na 400 osobników. Nie tworzyć drugiej implementacji. Testy sprzętowe pozostają do potwierdzenia. |
| Płytka | Waveshare ESP32-S3-Touch-AMOLED-1.75, okrągły ekran 466 × 466, flash 16 MiB, OPI PSRAM, RTC i IMU. Model 1.75C jest inny. |
| Katalog | 984 gatunki, 499 z dwoma typami, 10 regionów, 30 miejsc starterów. Hisui współdzieli startery. Brakuje 41 grafik z zakresu 1–1025. |
| Stan obecny | Opieka, wyprawy, kroki, dzienne zadania, spotkania, typy, PvE, PvP, wymiana rezerw przez ESP-NOW, czapki, Pokédex, czterosekundowa gra łapania. |

### Przed pierwszą zmianą

- [ ] Przeczytaj `CLAUDE.md`, `AGENTS.md`, `README.md`, `WORLD_PL.md`, `docs/plan-box-pokeballs.md`, `docs/pocket-ui.md`, `docs/pvp-protocol.md` oraz odpowiednie instrukcje podkatalogów. Starsze opisy w `docs/history/` porównaj z kodem.
- [ ] Sprawdź bieżący stan. Nie wypisuj sekretów, nazw trenerów ani prywatnych danych urządzeń w logu publikowanym w PR.

```bash
git status --short --branch
git worktree list
git fetch origin --prune --tags
git log -5 --oneline origin/main
gh pr list --state open --base main
gh pr view 21 --json state,baseRefName,headRefName,headRefOid,mergeable,reviewDecision,statusCheckRollup
gh release view --json tagName,url
gh run list --limit 5
curl -fsSL https://lordtaylor.github.io/TamaPokeBattle/manifest-world.json
```

- [ ] Gdy #21 jest otwarty, pobierz aktualny diff i załóż osobny worktree do oceny jego wskazanego SHA. Nie nadpisuj gałęzi autora. Jeśli został scalony, zacznij od świeżego `origin/main`. Jeśli zamknięty bez scalenia, ustal powód przed wykorzystaniem zmian.
- [ ] Oddziel lokalne zmiany użytkownika. Szczególnie chroń `tools/sdcard/all/`, `forms/`, `gen6/` oraz `web/sprites-forms.pak`. Nie stosuj globalnego czyszczenia ani dodawania wszystkich plików do commita.
- [ ] Zapisz wyniki testów bazowych, rozmiar aplikacji, identyfikator wersji i konfigurację partycji. Rozróżnij problemy zastane i regresje.

### Mapa kodu

| Obszar | Gdzie zacząć |
| --- | --- |
| Pętla gry, dotyk, ekrany, USB | `firmware/TamaPoke.ino` |
| Stan, zapis, drużyna, wymiana | `firmware/game/pet.*`, `pet_slot.h`, `pet_team.*`, `trade.*`, po #21 również `pokebox*` |
| Katalog i regiony | `firmware/catalog/regions.h`, `dex.h`, `tools/regions.csv`, `tools/regions.py`, `tools/gen_dex.py` |
| Walki i łapanie | `firmware/battle/`, `firmware/ui/catch_screen.h`, `firmware/pvp/`, `firmware/pvp-ui/` |
| Ekran i języki | `firmware/ui/`, `firmware/languages/` |
| Sprzęt i grafiki | `firmware/hardware/`, `tools/pack_regions.py`, `tools/assets/world/` |
| Instalator i testy | `web/pages/index.html`, `web/world.html`, `web/manifest-world.json`, `web/installer-gen3.js`, `tools/build_pages.py`, `tests/` |

Nie zmieniaj lokalnych identyfikatorów 1–395. Froakie to lokalne 387 i krajowe 656. Przechowuj osobno identyfikator gatunku i UID osobnika. Nie przenoś osobistej blokady statystyk aktywnego Froakiego na inne zwierzęta ani urządzenia. Zachowaj naturalną wagę, wiek i poziom, wygląd i wybór języka. Nie nadaj nowych przywilejów po pełnym resecie.

## 0a. Rewizja planu, 23.12.2026

Plan porównany z kodem `main` (`6dc70ea`) i #21 (`a5373e1`). Ta sekcja ma pierwszeństwo przed starszym opisem poniżej.

### Ustalenia, które zmieniają plan

| Nr | Ustalenie z kodu | Skutek |
| --- | --- | --- |
| R1 | #21 zawiera już `origin/main` razem z #20, nie ma konfliktów. Testy bazowe obu wersji przechodzą. | Nie trzeba osobno porównywać #20 i #21. Zostaje test na płytce. |
| R2 | Próg 90% rozmiaru jest **już przekroczony**. 1.37.2 ma 2 920 624 B (92,8%), #21 ma 2 928 272 B (93,1%) z 3 145 728 B. | Próg 90% alarmowałby zawsze. Nowe progi: ostrzeżenie 95% (2 988 441 B), blokada 100%. Do ostrzeżenia zostaje ok. 59 KiB na wszystkie wersje, więc raport rozmiaru przechodzi do 1.38, a odzyskanie miejsca (1.39-C) musi być gotowe **przed** 1.40. |
| R3 | `PetSlot` ma 40 B, a generacja Pokéboxa mieści najwyżej 40,92 B na rekord przy 400 osobnikach. | Nie da się dołożyć ani jednego bajtu bez zmiany układu flash. Wszystkie nowe pola osobnika (data zdobycia, akcesoria, odroczenie ewolucji) łączymy w **jedną** migrację `PetSlot v2` + `PBX2`, zamiast kilku. |
| R4 | Osobnik nie ma daty ani numeru zdobycia, a zwolnione miejsca w Pokéboxie są używane ponownie. | Sortowanie „po kolejności zdobycia” z 1.38-C jest dziś niewykonalne. Przeniesione do `PetSlot v2`. W 1.38: numer, poziom, nazwa. |
| R5 | We flagach `PetSlot` wolne są bity 6 i 7. `Trade` odrzuca rekord z którymkolwiek z nich, także na starszym firmware. | Ulubiony = bit 6, bez migracji. Blokada wymiany ulubionego działa od razu po obu stronach. Bit 7 zostaje w rezerwie. |
| R6 | **Luka:** gdy drużyna ma miejsce, ale zapis NVS zawiedzie, złapany stworek przepada, mimo wolnego Pokéboxa. | Naprawa w 1.38-D: próba w Pokéboxie, a przy podwójnym błędzie ekran zostaje i można ponowić. |
| R7 | **Luka:** po złapaniu przycisk „Do pudełka” zapisuje tylko wpis w Pokédexie. Obok jest Pokébox, więc dziecko może stracić stworka przez nazwę. | Przycisk mówi wprost „Tylko wpis w kolekcji”. |
| R8 | `SAVEPUT` nadpisuje aktywnego stworka bez kopii i działa także przy niedokończonej wymianie. Import nadaje nowy UID. | Odmowa importu przy otwartym dzienniku w 1.38-D. Kopia przed importem zostaje w 1.38-B. |
| R9 | `AGENTS.md` odsyła do nieistniejącego `PROJEKT_KONTEXT.md` i każe odpowiadać po niemiecku. | Z Jarkiem pracujemy po polsku. Plik do uporządkowania osobno. |
| R10 | Pokédex przegląda cały katalog do 18 razy na jedno odświeżenie strony (16 komórek + 2 liczniki). | Potwierdza 1.39-B punkt 1. Mała, bezpieczna zmiana, więc przechodzi do teraz. |

### Braki obecnego backupu v4 (tabela z 1.38-B)

| Dane | W kopii | Uwagi |
| --- | --- | --- |
| Aktywny stworek: parametry, geny, trening, wiek, imię, medale | tak | po imporcie dostaje nowy UID |
| Aktywny: czapka, pochodzenie „złapany”, UID, ulubiony | nie | czapka znika po imporcie |
| Drużyna (5 rezerw) i Pokébox (400) | nie | największy brak |
| Pokédex, shiny, złapane, rekordy, seria, zadania, kroki, plecak, wyprawa | tak | |
| Imię trenera, poziom trenera, historia i odznaki PvP, ochrona przed farmieniem | nie | imię i postęp dołączyć, identyfikatorów rywali nie |
| Język, dźwięk, oszczędzanie energii | nie | dołączyć jako ustawienia |
| Dzienniki `teamsw`, `trade`, flaga walki PvP | nie | celowo, eksport ma wtedy odmówić |

### 1.38-D. Ochrona i wygoda kolekcji (scalone do `main` 23.12.2026, `df47ab0`)

Dwa niezależne PR-y. Zero migracji zapisu, zero zmian w instalatorze.

**PR A `feat/dex-index`, baza `main`** • https://github.com/LordTaylor/TamaPokeBattle/pull/22

- [x] Jeden indeks widocznych gatunków, budowany raz na odświeżenie i wspólny dla rysowania i dotyku.
- [x] Nowy filtr Pokédexu **„Brakujące”**: czego jeszcze nie mam w tej krainie.
- [x] Licznik postępu wybranej krainy, np. „Kanto 37/151”.
- [x] Raport rozmiaru w `tools/build_world.sh` z progami z R2.

**PR B `feat/collection-guard`, baza `feat/pokebox` (#21)** • https://github.com/LordTaylor/TamaPokeBattle/pull/23

- [x] R6, R7 i R8.
- [x] **Ulubiony (serce)** dla aktywnego, drużyny i Pokéboxa. Blokuje wypuszczenie i wymianę, zachowuje się przy zamianie i transferze.
- [x] **Przytrzymaj 2 sekundy, aby wypuścić** w trzech miejscach: aktywny, drużyna, Pokébox. Pasek postępu, zsunięcie palca anuluje, chwilowy brak odczytu dotyku nie przerywa.
- [x] Filtr Pokéboxa: wszystkie, ulubione, Shiny, kraina. Puste filtry są pomijane. Sortowanie: numer krajowy, poziom, nazwa. Zmiana widoku nie zapisuje flash.
- [x] Oznaczenie **„Nowy!”** na ekranie wymiany, gdy oferowanego gatunku nie ma jeszcze w kolekcji.

**Odbiór** — testy natywne nowej logiki, w tym błąd NVS przy łapaniu i zachowanie serca po restarcie, zamianie i transferze. Kompilacja wydania mieści się w partycji. Na płytce do sprawdzenia: dotyk przy krawędzi, płynność paska, czytelność serca.

**Wyniki z płytki, 23.12.2026** (kompilacja testowa PR A + PR B, dotyk symulowany przez USB)

| Próba | Wynik |
| --- | --- |
| 400 stworków i 401. | 401. odrzucony, najdłuższy zapis 96 ms |
| 6 resetów w trakcie serii zapisów | magazyn poprawny po każdym, nic nie ubyło |
| Lista 400 stworków, sortowanie po nazwie | ok. 3,4 ms |
| Indeks Pokédexu | ok. 0,4 ms |
| Rozmiar PR A / PR B / razem | 2 920 720 B (92,8%) / 2 934 784 B (93,3%) / 2 935 104 B (93,3%) |

Do ostrzeżenia 95% zostaje ok. 52 KiB.

**Zostało do sprawdzenia**

- [ ] Przytrzymanie prawdziwym palcem, także przy krawędzi, oraz PWR w trakcie trzymania.
- [ ] Wymiana na dwóch płytkach: „nowy!” i odmowa dla ulubionego.
- [ ] Odcięcie zasilania w trakcie zapisu (sprawdzony był tylko reset).

**Znalezione przy okazji**

- [ ] **Język po aktualizacji 1.37.0 → 1.37.2.** Wersja 1.37.0 bez zapisanego wyboru startowała po polsku, 1.37.2 (`7ff7b88`) startuje po angielsku. Kto nigdy nie wybrał języka, po aktualizacji zobaczy angielski. Trzeba zdecydować: opis w instalatorze albo pytanie o język przy pierwszym starcie.
- [ ] Dialog wypuszczania aktywnego stworka pokazuje gatunek (GRENINJA) zamiast imienia. Do poprawy razem z 1.38-A.
- [ ] Kopia v4 nie przenosi serca. Dołączyć w 1.38-B.

### Nowe propozycje na później

- **Poszukiwany dnia (1.40-A).** Jeden brakujący gatunek z wybranej krainy na dzień, z sylwetką i trochę większą szansą spotkania. Losowany z daty, więc nie wymaga nowego zapisu.
- **Dubel w Pokéboxie (1.40-C).** Oznaczenie powtórzonych gatunków i filtr „do wymiany”. Zachęca do wymiany zamiast wypuszczania.
- **Kosz na 24 godziny (`PetSlot v2`).** Wypuszczony osobnik wraca przez dobę. Wymaga miejsca w nowym układzie flash.
- **Automatyczna kopia Pokéboxa na microSD (1.38-B).** Tylko gdy karta jest włożona, bez uzależniania gry od karty.

### Poprawiona kolejność

> **Decyzja Jarka, 23.12.2026:** najpierw cały kod od 1.38 do 1.42, potem testy, jedno wydanie i na końcu strona. Osobne wydania 1.38.0–1.41.0 odpadają.

1. ~~#21 oraz 1.38-D (PR A i PR B)~~ scalone 23.12.2026.
2. 1.38-B (pełny backup).
3. 1.39-A i 1.39-C, czyli pomiary i odzyskanie miejsca.
4. 1.39-B reszta, `PetSlot v2`, dopiero potem 1.40 i dalej.

## 1.38.0 • Kolekcja i ochrona postępów

### 1.38-A. Dokończenie Pokéboxa i przegląd #20

- [ ] Sprawdź obsługę usunięcia aktywnego stworka, ostatniego członka drużyny i starego zapisu. Użytkownik przed decyzją widzi imię, portret i skutek. Wyjście i cofnięcie nie zwalniają stworka.
- [ ] Rozdziel nazwy i ikony. **Pokédex** rejestruje gatunki. **Drużyna** mieści aktywnego partnera i pięć rezerw. **Pokébox** przechowuje do 400 indywidualnych osobników, również powtarzające się gatunki.
- [ ] Zweryfikuj przepływ z #21. Gdy rezerwy są pełne, pokaż, gdzie trafi zdobycz. Gdy oba magazyny są pełne, ostrzeż przed wydaniem zasobu i nie zgub osobnika bez decyzji gracza. Sprawdź błąd NVS mimo wolnego miejsca w drużynie.
- [ ] Przejrzyj zapis A/B na początku partycji `ffat`, dwie generacje po 16 KiB, sumy CRC, zapis nagłówka na końcu, odczyt zwrotny, marker inicjalizacji i regułę wyboru ostatniej poprawnej generacji. Sprawdź, czy obszar jest wolny na każdym wspieranym układzie. Nie montuj i nie formatuj tej partycji jako systemu plików.
- [ ] Przenoszenie między magazynami zapisuje cel przed usunięciem źródła. Po restarcie rozwiąż przerwane przenoszenie po UID. Dwa różne rekordy z tym samym UID wymagają ochrony obu kopii i diagnostyki. Sprawdź kolizje UID także przy wymianie, wykluciu, łapaniu i imporcie.
- [ ] Obsłuż blokadę zmian podczas wymiany, PvP, zapisu i odzyskiwania. Nie traktuj uszkodzonej lub nowszej wersji jako pustego magazynu. Zaproponuj odzyskanie z kopii bez wymuszania resetu.

**Odbiór** — testy 0, 1, 399, 400 i próby dodania 401. osobnika. Sprawdź przejścia 5/6 oraz 395/396 na liście po pięć. Model awarii przerywa każdy etap zapisu. Po odzyskaniu porównaj zbiór UID, zawartość rekordów i liczbę przyznanych nagród. Przed testami zaniku zasilania użyj osobnego zapisu próbnego i uzyskaj zgodę Jarka.

### 1.38-B. Pełny backup i przywracanie

Szczegóły wdrożenia opisują [PR #24](https://github.com/LordTaylor/TamaPokeBattle/pull/24) i [PR #25](https://github.com/LordTaylor/TamaPokeBattle/pull/25).

Obecny format v4 ma 532 bajty, limit bufora 576. Same rekordy 400 × 40 bajtów zajmują 16 000 bajtów. Samo zwiększenie bufora na stosie pętli gry byłoby ryzykowne.

- [ ] Zrób tabelę pól eksportowanych i pomijanych. Uwzględnij aktywnego osobnika z UID, rezerwy, Pokébox, imię trenera, czapki, wygląd, Pokédex, statystyki, kroki, zadania, plecak, ustawienia, postęp regionalny i historię. Odróżnij postęp gracza od identyfikatorów sprzętu i lokalnych wyjątków.
- [ ] Zachowaj import starszych formatów v1–v4. Dodaj wersjonowany eksport strumieniowy z nagłówkiem, długościami, numerami fragmentów, kontrolą integralności i potwierdzaniem odbioru. Ogranicz pamięć roboczą i czas oczekiwania. Nie zmieniaj po cichu kontraktu `SAVEGET` i `SAVEPUT`.
- [ ] Przed importem sprawdź wersję, rozmiar, liczbę rekordów, UID, gatunki, zakresy, flagi, sumy i kompletność. Pokaż użytkownikowi datę, wersję, liczbę stworków oraz stan przed i po. Odrzuć nieobsługiwane pliki przed pierwszym zapisem.
- [ ] Przed nadpisaniem utwórz kopię bezpieczeństwa. Zaprojektuj transakcję obejmującą NVS i Pokébox z trwałym stanem odtwarzania. Najpierw przygotuj i sprawdź dane, potem zatwierdź. Po awarii odtwórz cały poprzedni albo cały nowy stan. Dwie kopie samego Pokéboxa nie zapewniają spójności z NVS.
- [ ] Wstrzymaj import i eksport podczas nierozstrzygniętej wymiany. Nie kopiuj sesji radiowych ani stanu zatwierdzonej oferty na drugą płytkę. Opisz ograniczenie offline dotyczące odtworzenia starej kopii po wymianie.
- [ ] Dodaj na stronie Pages oraz w instalatorze lokalnym przyciski **Zapisz kopię** i **Przywróć**. Plik pozostaje na komputerze. Nie wysyłaj danych na serwer. Po operacji zwolnij port USB.

**Odbiór** — eksport → import → restart → ponowny eksport daje równoważny stan po uwzględnieniu zegara. Przetestuj pełny magazyn, brak karty, urwany USB, brak miejsca, nieznaną wersję, uszkodzony plik i powrót ze starszego firmware. Oddziel scenariusz powrotu do wcześniejszej aplikacji od przywrócenia starszego zapisu.

### 1.38-C. Wygoda i ochrona dzieci

- [ ] Dodaj serce ulubionego osobnika (gwiazdka oznacza już Shiny). Zablokuj wypuszczenie i wymianę do świadomego zdjęcia ochrony. Przy trwałym wypuszczeniu wymagaj przytrzymania przez proponowane 2 sekundy, z paskiem postępu i anulowaniem po odsunięciu palca.
- [ ] Dodaj filtry według regionu, typu, ulubionych i Shiny, sortowanie po numerze, nazwie i poziomie (kolejność zdobycia dopiero z `PetSlot v2`, patrz R4). Zacznij od filtrów obrazkowych i skoku do litery, żeby nie wymagać pisania na małym ekranie.
- [ ] Dla pierwszej wersji udostępnij wymianę z magazynu przez bezpieczne przeniesienie do wolnej rezerwy. Wymianę bezpośrednią wdrażaj dopiero po rozszerzeniu dziennika o identyfikator i generację magazynu. Nie dubluj protokołu.
- [ ] Każda odmowa wyjaśnia przyczynę i następny krok. Sprawdź pełną drużynę, pełny Pokébox, toczącą się walkę, brak partnera i przerwany zapis. Śpiący aktywny partner nie powinien blokować wymiany rezerwy.

**Warunek wydania** — potwierdzona migracja starych zapisów, działająca kopia pełnej kolekcji, test dwóch urządzeń z danymi próbnymi oraz aktualny instalator. Jeżeli brakuje miejsca na funkcje bezpieczeństwa, przenieś pomiary i niezbędne optymalizacje z 1.39 przed dalszą rozbudowę.

## 1.39.0 • Szybkość, pamięć i bateria

### 1.39-A. Pomiary przed zmianami

Użyj tych samych ustawień, scen, danych testowych i wersji bibliotek przed zmianą i po niej. Zmierz pierwszy start oraz powrót do wcześniej odwiedzonego ekranu. Wykorzystaj istniejące `PERF`, `HEALTH`, `SAVEINFO`. Dodatkowe pomiary ogranicz do kompilacji diagnostycznej.

| Scenariusz | Co mierzyć | Proponowany próg odbioru |
| --- | --- | --- |
| Pokédex, ostatnia strona, filtry | 50 zmian strony i filtrów, mediana i p95 od dotyku do widocznej reakcji | p95 poniżej 200 ms lub udokumentowane ograniczenie i poprawa względem bazy |
| Pokébox z 400 osobnikami | Przewijanie, filtrowanie, wkładanie, wyjmowanie, kasowanie sektorów | Brak zgubionych dotknięć, podwójnego wykonania i niewidocznego oczekiwania |
| Dom, walka, łapanie | Czas klatki, opóźnienie wejścia, liczba pełnych odświeżeń | Brak migania i zmian w czterosekundowym oknie łapania |
| 100 cykli ekranów i radia | Wolna sterta, minimum, największy blok, PSRAM, zapas stosu | Brak narastającego spadku po rozgrzaniu |
| Zapis i odczyt | Liczba wywołań, faktycznych zapisów, czas i błędy | Mniej zbędnych operacji przy zachowaniu trwałości |
| Bateria | Średni pobór podczas 30 min spaceru, bezczynności i 10 min gry, stała jasność | Cel redukcji o 10% w bezczynności, potwierdzony pomiarem |

Jeśli nie ma miernika, opisz wyłącznie wskaźniki zastępcze, np. czas aktywności radia i wyświetlacza. Nie wyliczaj z nich pozornego czasu pracy baterii. Zasilanie przez USB może zafałszować wyniki.

### 1.39-B. Kolejność optymalizacji

1. **Pokédex.** `galleryFilteredCount()`, `galleryPageCount()` i `galleryDexAt()` obecnie wielokrotnie przeglądają katalog. Przygotuj jeden indeks widocznych ID po zmianie filtrów albo kolekcji. Dla 984 pozycji typu uint16_t koszt wynosi 1968 bajtów. Współdziel indeks między rysowaniem a dotykiem. Po zmianie filtra skoryguj numer strony. Testuj pustą listę i niepełny ostatni wiersz.
2. **Pokébox.** Sortuj indeksy rekordów w RAM. Nie przepisuj pamięci flash po zmianie sortowania. Sprawdź najgorszy czas zapisu pełnej generacji przed zmianą formatu.
3. **Zapisy.** Przejrzyj `Pet::save()`. Policz faktyczne zapisy, bo liczba wywołań Preferences nie musi odpowiadać zużyciu flash. Oddziel rzadko zmieniane ustawienia od bieżących parametrów. Łącz jedynie zmiany, których krótką utratę gra dopuszcza. Transakcje wymiany, odbiór nagrody, transfer i wypuszczenie zatwierdzaj trwale przed komunikatem sukcesu.
4. **Grafika.** Sprawdź flagi zmian i pełne odświeżenia. Ogranicz renderowanie nieruchomych ekranów. Przetestuj częściowe odświeżanie tylko wtedy, gdy sterownik i synchronizacja DMA na to pozwalają. Zachowaj poprawkę jasności po dotyku. Rozważ mały bufor ostatnich animacji PSRAM z limitem i bezpiecznym powrotem do podstawowej grafiki.
5. **Energia.** Wyłączaj radio po zakończeniu bezczynnej sesji, respektując wznowienie transakcji. Sprawdź naliczanie kroków przy wygaszonym ekranie, wybudzenie, zmianę dnia i brak fałszywych dotknięć. Nie zmieniaj parametrów ładowania w ramach optymalizacji UI.

### 1.39-C. Budżet aplikacji i partycji

W obecnym układzie aplikacja ma 3 145 728 bajtów. Według opisu #21 kompilacja zajmowała 2 928 272 bajty, czyli pozostawało 217 456 bajtów, około 212 KiB. Zweryfikuj to dokładnie z wbudowanymi grafikami. Nie myl pamięci programu, flash przeznaczonej na zapis, wewnętrznego RAM i PSRAM.

- [ ] Dodaj raport rozmiarów do procesu budowania. Próg ostrzeżenia to 95% (90% jest już przekroczone, patrz R2), a przekroczenie partycji blokuje wydanie. Porównuj wielkość rzeczywistego pliku BIN z limitem.
- [ ] Przed zmianą partycji sprawdź mapę linkera, zbędne tablice, powielone ciągi i nieużywane zasoby. Zmierz, ile da się odzyskać bez migracji.
- [ ] Osobny prototyp może przenieść skompresowane grafiki poza kod. Oszczędność rzędu 1 MiB jest hipotezą. Najpierw przygotuj mapę obszarów z wyrównaniem sektorów, wykrywaniem kolizji oraz planem aktualizacji z poprzednich instalatorów. Chroń NVS, obie generacje Pokéboxa i obie partycje aplikacji.
- [ ] Zasoby muszą mieć wersję, weryfikację kompletności i ścieżkę odzyskania. Przy uszkodzeniu lub braku pakietu gracz nadal ma widzieć menu i możliwość naprawy. Nie uzależniaj podstawowej gry od microSD. Nie publikuj zmiany układu bez kopii, testu migracji i powrotu.

## 1.40.0 • Spacer, regiony, jajka i ekwipunek

**Zależność** — trwały magazyn osobników, rozszerzalny backup i odzyskane miejsce w partycji aplikacji (R2). Wprowadzaj moduły osobno. Każdy nowy trwały licznik dodaj do eksportu, migracji i resetu.

### 1.40-A. Paszport trenera i podróże

- [ ] Rozdziel wybrany region podróży, pochodzenie startera oraz filtr Pokédexu. Zmiana filtra nie zmienia spotkań. Starszym zapisom pozostaw dotychczasowe spotkania do świadomego wyboru.
- [ ] Ekran „Podróż” pokazuje nazwę krainy, trzy przykładowe sylwetki, liczbę odkrytych gatunków i postęp spaceru. Na jednej stronie maksymalnie cztery duże cele dotykowe. Wykorzystaj istniejące dane dziesięciu regionów.
- [ ] Wspólny dobór gatunku dla spaceru i dobrowolnej walki uwzględnia region, rzadkość i porę dnia. Przetestuj Hisui z małą pulą i starterami współdzielonymi z innymi krainami. Przy pustej puli poluzuj ograniczenia w opisanej kolejności, bez nieskończonego losowania.
- [ ] Dodaj lokalną pogodę w grze, np. deszcz i słońce. Ma wpływać na wagi spotkań. Bez GPS i usług internetowych. Pokaż efekt ikoną i krótkim tekstem. Zadbaj, aby bonus nie wypierał pozostałych gatunków.

### 1.40-B. Inkubator spacerowy

- [ ] Osobny inkubator z jednym miejscem, niezależny od jajka pierwszego towarzysza. Proponowane cele to 500, 1500 i 3000 kroków. Wykorzystaj istniejący licznik IMU. Ekran pokazuje pozostałe kroki i pękającą skorupkę.
- [ ] Licz tylko nowy przyrost kroków od włożenia jajka. Obsłuż północ, restart, korektę zegara, wyzerowanie licznika i powtarzające się próbki. Nie naliczaj postępu wstecz.
- [ ] Po osiągnięciu celu zapisz stan „gotowe”. Wylosuj wynik raz i nadaj UID raz. Gdy brakuje miejsca, zachowaj jajko do odbioru. Przerwanie animacji nie może dać drugiego stworka.
- [ ] Weryfikuj progi cel minus jeden, dokładny cel i cel plus jeden. Sprawdź odbiór po restarcie i po imporcie kopii.

### 1.40-C. Plecak i polowanie na Shiny

- [ ] Rozwiń obecny ekwipunek o różne kule, przysmaki i przedmioty ewolucyjne. Dla każdego ustal źródło, limit, efekt, moment zużycia oraz zachowanie po anulowaniu. Nie zabieraj dotychczasowej możliwości bezpłatnej próby.
- [ ] Lepsza kula może poszerzyć pole trafienia. Pierścień nadal rośnie i maleje przez cztery sekundy. Trafienie oznacza sukces bez dodatkowego losowania. Chybienie i timeout oznaczają brak złapania. Zachowaj sygnał niezależny od kolorów oraz ochronę przed przejęciem poprzedniego kliknięcia.
- [ ] Dodaj widoczną serię spotkań z jednym gatunkiem. Ustal limit premii Shiny i jej relację z istniejącą premią za kroki. Zapisz zasady naliczania i przerwania serii. Zwykła przerwa w grze nie powinna karać dziecka.
- [ ] Uruchom symulacje ze stałym ziarnem dla 10 regionów. Raportuj osiągalność, udział typów, odsetek rzadkich spotkań oraz łączny bonus Shiny. Sprawdź wszystkie istniejące poziomy rzadkości i granice czasu łapania.

## 1.41.0 • Liderzy, odznaki, liga i album przygód

### 1.41-A. Liderzy i liga

- [ ] Najpierw zbuduj jedną kompletną krainę z ośmioma autorskimi wyzwaniami. Liderzy mają czytelną specjalizację i podpowiedź użytecznego typu. Dobierz poziomy do możliwości gracza. Używaj obecnego silnika walki i dostępnych zasobów.
- [ ] Za pierwsze zwycięstwo przyznaj jedną odznakę. Rewanż pozostaje dostępny bez mnożenia nagrody. Po ośmiu wyzwaniach odblokuj finał. Przegrana nie kasuje odznak.
- [ ] Opisz wyzwania danymi i waliduj je generatorem. Dopiero po testach pierwszego regionu rozszerz na kolejne. Docelowo do 80 odznak, o ile pozwalają na to balans i pamięć. Nie kopiuj konkretnych postaci liderów ani scen z innych gier.
- [ ] Sprawdź brak blokady przy słabszym starterze, typach odpornych na atak gracza i małej puli gatunków. Oddziel wyniki PvE, ligi i PvP.

### 1.41-B. Album, osiągnięcia i garderoba

- [ ] Album przechowuje ograniczoną liczbę najnowszych zdarzeń, np. 50. Zapisuj datę gry, gatunek, region i rodzaj zdarzenia. Nie przechowuj dokładnej lokalizacji, adresów MAC ani pełnych danych drugiego trenera.
- [ ] Rozbuduj obecne medale i zadania o osiągnięcia kolekcjonera, odkrywcy oraz opiekuna. Pokaż najbliższy osiągalny cel. Nagrody są jednorazowe i możliwe do zdobycia bez drugiego urządzenia.
- [ ] Nowe czapki, okulary i dodatki odblokowuj za osiągnięcia. Zachowaj istniejące identyfikatory, słomkowy kapelusz z czerwoną wstążką, kapeć, myszkę, koronę, żabkę i czapkę czarodzieja. Pozostaw opcję zdjęcia.
- [ ] Obecne pole czapki wykorzystuje trzy bity. Nie przekraczaj zakresu 0–7. Dodatkowe akcesoria wymagają jawnej migracji albo osobnego rekordu powiązanego z UID. Zrób to w ramach wspólnej migracji `PetSlot v2` (R3). Ponownie policz pojemność stron Pokéboxa przed zmianą rozmiaru PetSlot. Sprawdź podgląd w domu, po zmianie drużyny, wymianie i restarcie.

## 1.42.0 • Gra razem

### 1.42-A. Wspólne rajdy

- [ ] Zacznij od jednego przeciwnika i dwóch trenerów przeciwko niemu. Jeden tworzy sesję, drugi dołącza, obaj porównują kod i wybierają stworka. Dotychczasowe PvP i wymiana pozostają osobnymi trybami.
- [ ] Wykorzystaj transport ESP-NOW i istniejące mechanizmy numerowania, ponawiania i walidacji. Zaprojektuj wspólną numerację tur, uzgadnianie wyników, limit oczekiwania i czytelną informację, kto wykonuje ruch.
- [ ] Rozłączenie w menu nie powoduje kary. Po przerwaniu walki uczestnicy mogą wznowić sesję lub bezpiecznie zakończyć zgodnie z jej stanem. Nagroda ma trwały identyfikator zapobiegający wielokrotnemu naliczeniu.
- [ ] Sprawdź wersje protokołu i zasad. Jeżeli zmieniasz wspólny format walki, zastosuj reguły z `firmware/pvp/pvp_battle.h`. Starszy klient ma zobaczyć potrzebę aktualizacji przed rozpoczęciem sesji.

### 1.42-B. Prezenty i bezpośrednia wymiana

- [ ] Zacznij od prezentów niepochłaniających rzadkiego zasobu, np. jednej dziennej paczki z wyprawy. Pokaż zawartość obu graczom, wymagaj zgody odbiorcy i sprawdź miejsce w plecaku.
- [ ] Dla przekazywania posiadanych przedmiotów zapewnij trwałą rezerwację, potwierdzenia, powtórzenie bez duplikacji i bezpieczne wznowienie po restarcie. Bez rozstrzygnięcia nie usuwaj transakcji wyłącznie po upływie czasu.
- [ ] Przy bezpośredniej wymianie z Pokéboxa pokaż portret, gatunek, poziom, Shiny i wyposażenie obu stron. Zamroź ofertę po zgodzie. Zmiana oferty wymaga ponownego potwierdzenia. Zweryfikuj wszystkie kombinacje drużyna–drużyna, drużyna–Pokébox i Pokébox–Pokébox.
- [ ] Obecna transmisja ESP-NOW jest nieszyfrowana. Kod służy do porównania ekranów. Nie opisuj go jako uwierzytelnienia. Ogranicz dane wysyłane przed zgodą, informuj o grze z zaufanymi osobami i nie dodawaj otwartego czatu.
- [ ] Testuj na symulowanych łączach i dwóch płytkach z próbnymi stanami gry. Wymuś brak pakietów, duplikaty, zmianę kolejności, utratę ostatniego potwierdzenia, restart każdej strony, pełną pamięć, równoczesne anulowanie i obecność trzeciej płytki.

## Wspólne wymagania UI i testów

- Na ekranie 466 × 466 umieszczaj ważne elementy wewnątrz koła. Używaj istniejących komponentów nadawania etykiet, portretów i nawigacji. Dziel przeładowane ekrany na krótsze kroki. Jedna główna czynność na ekran, widoczne cofnięcie, tekst i symbol obok koloru.
- Dla nowego zapisu język angielski. Zachowaj świadomy wybór użytkownika. Dodaj teksty do tabel wszystkich siedmiu języków. Sprawdź znaki, formaty, najdłuższe napisy, dotyk na granicach przycisków i odrzucanie dotyku po przejściu między ekranami.
- Zachowaj oryginalne autorstwo i podziękowania dla ShadowEnemyx, socquique, SpriteCollab i PokéAPI. Używaj zasobów dostępnych w projekcie lub dostarczonych przez użytkownika. Nie dołączaj prywatnych zapisów ani danych z urządzeń do repozytorium i materiałów wydania.
- Najpierw uruchom testy na komputerze. Kompilację wykonuj w odizolowanym worktree, ponieważ `tools/build_world.sh` zapisuje cztery pliki instalatora w `web/firmware/`. Nie dołączaj ich do zwykłego PR przypadkiem.

```bash
make -C tests clean
make -C tests test
git diff --check
git diff --check origin/main...HEAD
bash tools/build_world.sh
OUT=$(mktemp -d)
python3 tools/build_pages.py "$OUT/site"
python3 -m http.server 8000 --bind 127.0.0.1 --directory "$OUT/site"
```

Ostatnie polecenie uruchamia serwer do testu interaktywnego. Zamknij go po sprawdzeniu. Jeżeli host wymaga SDK, użyj zainstalowanego SDK, bez wpisywania ścieżek z komputera Jarka do repozytorium. Dla zmian PvP dodatkowo zbuduj `bash tools/build_pvp_bot.sh "$OUT/bot"`. Zweryfikuj ścieżki ponownie, jeśli struktura repo się zmieniła.

### Macierz odbioru przed wydaniem

| Obszar | Minimalny dowód |
| --- | --- |
| Stary i nowy zapis | Rejestr sprawdzonych wersji, wynik migracji, odczyt po restarcie, zgodność UID i liczników |
| Pamięć | Rozmiar BIN i partycji, zapas RAM, zachowanie po 100 cyklach, czasy zapisu |
| Katalog i walka | Liczba gatunków, regiony, startery, podwójne typy, skuteczność, zgodność PvP |
| UI | Zrzuty wejścia, sukcesu, błędu i pełnego magazynu, test geometrii oraz dotyku |
| Sprzęt | Oddzielne wyniki z kartą i bez niej, zimny start, uśpienie, wybudzenie i ponowne połączenie |
| Instalator | Chrome lub Edge na komputerze, zachowanie bez Web Serial, anulowanie, manifest, wszystkie obrazy i ich sumy |
| Dwie płytki | Tylko testowe osobniki, brak duplikacji, odtworzenie po rozłączeniu, brak wpływu na aktywnego partnera |

### Procedura sprzętowa i publikacja

1. Potwierdź zgodę na konkretną operację i urządzenie. Rozpoznaj sprzęt po odczycie stanu i identyfikatorze, nie po samym numerze portu. Nie przerywaj rzeczywistej walki ani wymiany.
2. Przed wgraniem odczytaj aktualny zapis, układ partycji i wersję. Zabezpiecz osobno NVS oraz obszary danych poza NVS, w tym obie generacje Pokéboxa. Sprawdź rozmiary i sumy kopii. Zachowaj poprzedni firmware lokalnie poza repozytorium. Przetestuj odtwarzanie na danych próbnych.
3. Przy aktualizacji pozostaw **Erase device** wyłączone. Reset danych i celowe odłączanie zasilania w trakcie zapisu wymagają osobnego, jednoznacznego zlecenia. Po aktualizacji sprawdź uruchomienie, kolekcję, UID i postęp po ponownym starcie.
4. Przed wydaniem porównaj wersję w źródłach, manifestach, stronach, README i rzeczywistym pliku BIN. Sprawdź `tools/build_world.sh`, `tools/build_pages.py`, `.github/workflows/pages.yml`, `web/pages/index.html`, `web/world.html`, nazwy archiwów oraz odnośniki do microSD. Zostaw historyczny instalator Gen 3 oddzielnie. Usuń z publicznej kompilacji funkcje diagnostyczne.
5. Po zleceniu publikacji utwórz PR, sprawdź bazę, SHA i wymagane kontrole. Po scaleniu oznacz właściwy commit. Przygotuj instalator ZIP, opcjonalny pakiet microSD, SHA256SUMS i notatki z migracji. Sprawdź działanie GitHub Actions i ponownie pobierz pliki z Pages oraz Release. Porównaj ich sumy. Sam merge kodu firmware nie aktualizuje binariów.
6. Zapisz wynik oddzielnie dla źródeł, `main`, wydania, strony i każdej płytki. Podaj, które scenariusze sprawdzono fizycznie, które w symulacji i których nie wykonano.

## Raport po każdej sesji Claude Code

Uzupełnij poniższy wzór w lokalnym dzienniku poza repozytorium albo w odpowiedzi dla Jarka. Zachowaj ten plan jako punkt odniesienia.

```text
Wersja i zadanie
Baza, gałąź, commit i PR
Stan przed zmianą
Co działa teraz i jak to sprawdzić w grze
Zmienione pliki i formaty danych
Testy wykonane i wyniki
Pomiary przed i po
Wpływ na starsze zapisy i sposób powrotu
Stan main, Release, Pages i sprzętu
Otwarte problemy i niewykonane testy
Następne konkretne zadanie
```

**Historyczne kryterium pierwszego etapu** — ustalony stan #21, porównanie jego zmian z #20, działający na danych próbnych transfer do Pokéboxa i z powrotem, dowód zachowania UID po symulowanym przerwaniu oraz tabela braków pełnego backupu. Dopiero po tej weryfikacji przejdź do kolejnych funkcji kolekcji.
