# 1.38.0-world

Przesuń ekran domu w bok, otwórz Pokédex i dotknij „Krainy”.
Kolejne dotknięcia zmieniają filtr. W nowej grze krainy mają trzy strony.
Nie trzeba usuwać zapisu, aby spotkać nowe gatunki.

## Wymiana

Obaj trenerzy potrzebują stworka w zapasowej kulce. Po złapaniu wybierz
„Do drużyny”. Pudełko rejestruje tylko gatunki. Pokébox mieści do 400
stworków, ale do wymiany trzeba przenieść stworka do drużyny. Aktywny towarzysz zostaje u trenera.

Na obu urządzeniach otwórz Drużynę, dotknij zajętej zapasowej kulki i wybierz
„Wymień”. Sprawdź partnera, czterocyfrowy kod i obie oferty. Jeśli wszystko
się zgadza, obie osoby dotykają „Wymień”. Przed zatwierdzeniem można anulować.
Używaj z zaufanymi osobami w pobliżu. ESP-NOW działa bez routera, bez
szyfrowania i bez uwierzytelnienia. Kod służy do porównania ekranów.

W razie przerwania zapisu wróćcie razem do Drużyny. Użyjcie „Wznów wymianę”
na urządzeniach z oczekującym zapisem. Jeśli druga płytka już zakończyła,
otwórz na niej ponownie „Wymień” przy zapasowej kulce, aby odebrać ponowienie.
Nie potwierdzaj nowej oferty. Do rozstrzygnięcia wymiany zmiany drużyny są
zablokowane. Nie resetuj danych ani nie importuj kopii w trakcie wymiany.

## Kopia zapisu

Otwórz [stronę instalatora](https://lordtaylor.github.io/TamaPokeBattle/#backup) w Chrome lub Edge na komputerze.

- **Zapisz kopię** tworzy jeden plik: aktywny stworek, drużyna, Pokébox, Pokédex,
  postęp i ustawienia. Plik zostaje na twoim komputerze. Zawiera też imiona
  graczy z historii walk i numery płytek, od których masz odznaki.
- **Przywróć z pliku** sprawdza plik, pokazuje, co się zmieni, i najpierw zapisuje
  obecną grę. Potem płytka się restartuje. Jeśli zabraknie zasilania, dokończy
  przy następnym włączeniu.
- **Cofnij przywrócenie** oddaje grę sprzed przywrócenia.

Pełne przywracanie i cofanie działa od wersji 1.38. Starsze wersje kopiują tylko
aktywnego stworka i postęp, więc po aktualizacji zrób kopię jeszcze raz.

## Ulubione i wypuszczanie

Serce chroni stworka przed wypuszczeniem, wymianą i ucieczką. Aby wypuścić
stworka, przytrzymaj przycisk przez dwie sekundy. Pokébox można filtrować według
ulubionych, Shiny i krainy, a Pokédex według brakujących gatunków.

## Instalacja i język

Otwórz [instalator USB](https://lordtaylor.github.io/TamaPokeBattle/) w Chrome lub Edge na komputerze.
Kliknij **Polski**. Zrób kopię gry, podłącz płytkę kablem danych i kliknij **Połącz i zainstaluj**.
Wybierz port, pozostaw „Erase device” wyłączone i poczekaj na restart.

### Instalacja z pobranego archiwum

Pobierz [instalator World](https://github.com/LordTaylor/TamaPokeBattle/releases/download/v1.38.0-world/TamaPoke-World-1.38.0.zip).
Rozpakuj ZIP. W folderze z plikiem `world.html` uruchom
`python3 -m http.server 8000 --bind 127.0.0.1` (w Windows użyj `py` zamiast `python3`).
Otwórz [instalator](http://127.0.0.1:8000/world.html) w Chrome lub Edge.
Zrób kopię zapisu i pozostaw opcję „Erase device” wyłączoną.
Nowa gra zaczyna się po angielsku. Po wyborze startera i wpisaniu imienia
przesuń ekran główny w dół i przełącz język na polski.

Miniatury i podstawowe animacje działają bez karty. Opcjonalny pakiet microSD
z wydania na GitHubie rozpakuj do katalogu głównego karty po zabezpieczeniu
dotychczasowych plików. Pliki mają leżeć bezpośrednio w folderze `mons`.

Aby zbudować grę ze źródeł, uruchom `bash tools/build_world.sh`.
Skrypt odtworzy grafiki z plików w repozytorium i przygotuje instalator.
