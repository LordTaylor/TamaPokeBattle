# 1.37.0-world

Przesuń ekran domu w bok, otwórz Pokédex i dotknij „Krainy”.
Kolejne dotknięcia zmieniają filtr. W nowej grze krainy mają trzy strony.
Nie trzeba usuwać zapisu, aby spotkać nowe gatunki.

## Wymiana

Obaj trenerzy potrzebują stworka w zapasowej kulce. Po złapaniu wybierz
„Do drużyny”. Pudełko rejestruje gatunki i nie przechowuje indywidualnych
stworków do wymiany. Aktywny towarzysz zostaje u trenera.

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

## Lokalne zasoby

Uruchom python3 tools/pack_regions.py z katalogiem źródłowym sdcard
(zawierającym mons i all) oraz osobnym katalogiem wynikowym jako argumentami.
Skopiuj region_assets.h do katalogu szkicu przed kompilacją wersji lokalnej.
Zawiera miniatury i podstawowe animacje także dla płytek bez microSD.
Na kartę z dotychczasowymi zasobami można dodać do /mons pliki r984_00.bin,
r984_01.bin i na końcu r984.idx. Kopie zapisów i wygenerowane grafiki
pozostają poza Git.
