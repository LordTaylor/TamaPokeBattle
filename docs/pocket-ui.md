# Runde Spielansicht auf dem ESP32-S3

Die lokale Version `1.36.2-pocket` verwendet dieselben 466 × 466 Pixel für Darstellung und Berührung. Die Rechtecke in `pocket_layout.h` gelten für das Hauptbild, den Kampf gegen wilde Gegner und die Auswahl nach einem Fang. Der PvP-Bildschirm behält sein eigenes Layout.

## Bedienung

- Die erste Zeile öffnet die Futterauswahl und die Spiele, schaltet den Schlaf um und startet das Bad. Darunter liegen Kampf, Team und Box. Das Profil öffnet sich über den Pfeil oder durch Wischen nach oben.
- Die farbigen Angriffe verwenden die Typen des aktiven Tiers. Die Prozentzahl zeigt den Typenbonus gegenüber neutralem Schaden. Der mittlere Knopf wechselt zu schnellen, normalen und schweren Angriffen. Bei nur einem Typenangriff ist rechts der normale Angriff verfügbar.
- Ein Fang steht bereits vor der Auswahl im Sammelregister. Nur ein freier Teamplatz speichert zusätzlich ein spielbares Individuum. Bei vollem Team bleibt die Box wählbar.

## Lokaler Build

Die Sketch-Dateien einschließlich `pvp_strings.def` in ein separates Verzeichnis namens `TamaPoke` kopieren. Der folgende Aufruf baut nur die lokale Firmware. Er ändert weder die Web-Manifeste noch den Gerätespeicher.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB \
  --build-property "compiler.cpp.extra_flags=-DTAMAPOKE_GEN3_RELEASE -DTAMAPOKE_SCREEN_CAPTURE -DTAMAPOKE_POCKET_PL" \
  --build-path build-pocket TamaPoke
```

`TAMAPOKE_POCKET_PL` wählt Polnisch für den lokal markierten Spielstand ohne Sprachwahl. Eine gespeicherte Sprache hat Vorrang. `TAMAPOKE_SCREEN_CAPTURE` aktiviert für die lokale Kontrolle das USB-Kommando `FRAME`. Bei sichtbarem Hauptbild oder Wildkampf folgt auf die Zeile `RGB565 466 466` ein Block aus 434312 Bytes in Little-Endian-Reihenfolge. Sonst antwortet die Firmware mit `BUSY`. Diese beiden Optionen für öffentliche Builds weglassen.

## Tests

`make -C tests pocket-test` prüft die Trefferflächen, die Typenauswahl und das Zeichnen in allen sieben Sprachen. `make -C tests test` startet zusätzlich die übrigen Tests. Zum Erzeugen des Schriftatlas dient `python3 tools/make_pocket_font.py /Pfad/zu/DejaVuSans-Bold.ttf` mit Pillow. Die Lizenz liegt in `docs/licenses/DejaVu.txt`.
