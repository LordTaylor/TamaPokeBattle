# Runde Spielansicht auf dem ESP32-S3

Die Version `1.51.0-east-blue` verwendet dieselben 466 × 466 Pixel für Darstellung und Berührung. Die Rechtecke in `pocket_layout.h` gelten für das Hauptbild, den Kampf gegen wilde Gegner und die Auswahl nach einem Fang. Der PvP-Bildschirm behält sein eigenes Layout.

## Bedienung

- Die erste Zeile öffnet die Futterauswahl und die Spiele, schaltet den Schlaf um und startet das Bad. Darunter liegen Kampf, Team und Box. Box öffnet direkt die Pokébox. Über „Gatunki“ gelangt man zum Artenregister. Das Profil öffnet sich über den Pfeil oder durch Wischen nach oben.
- Die farbigen Angriffe verwenden die Typen des aktiven Tiers. Die Prozentzahl zeigt den Typenbonus gegenüber neutralem Schaden. Der mittlere Knopf wechselt zu schnellen, normalen und schweren Angriffen. Bei nur einem Typenangriff ist rechts der normale Angriff verfügbar.
- Ein Fang steht bereits vor der Auswahl im Sammelregister. Nur ein freier Teamplatz speichert zusätzlich ein spielbares Individuum. Bei vollem Team bleibt die Box wählbar.

## Lokaler Build

Für den vollständigen Build mit eingebetteten Grafiken `bash tools/build_world.sh` verwenden. Für die lokale Diagnose zuerst `bash tools/stage_sketch.sh TamaPoke` in einem frischen Checkout ausführen und die generierte `region_assets.h` in dieses Verzeichnis kopieren. Der folgende Aufruf baut nur die lokale Firmware. Er ändert weder die Web-Manifeste noch den Gerätespeicher.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB \
  --build-property "compiler.cpp.extra_flags=-DTAMAPOKE_GEN3_RELEASE -DTAMAPOKE_SCREEN_CAPTURE" \
  --build-path build-pocket TamaPoke
```

`LANG_DEFAULT` ist Englisch. Eine gespeicherte Sprache hat Vorrang. `TAMAPOKE_SCREEN_CAPTURE` aktiviert für die lokale Kontrolle das USB-Kommando `FRAME`. Bei sichtbarem Hauptbild, geöffneter Garderobe oder einem Wildkampf außerhalb der laufenden Fangrunde folgt auf die Zeile `RGB565 466 466` ein Block aus 434312 Bytes in Little-Endian-Reihenfolge. Sonst antwortet die Firmware mit `BUSY`. Für öffentliche Builds die Bildschirmaufnahme weglassen.

## Tests

`make -C tests pocket-test` prüft die Trefferflächen, die Typenauswahl und das Zeichnen in allen sieben Sprachen. `make -C tests test` startet zusätzlich die übrigen Tests. Zum Erzeugen des Schriftatlas dient `python3 tools/make_pocket_font.py /Pfad/zu/DejaVuSans-Bold.ttf` mit Pillow. Die Lizenz liegt in `docs/licenses/DejaVu.txt`.

## Garderobe

![Sechs Kopfbedeckungen](pocket/Czapki.png)

Im Profil öffnet der Knopf rechts vom Porträt die [Garderobe](pocket/wybor.png). Die Kacheln oder eine horizontale Wischgeste wechseln die Vorschau. „Zdejmij“ zeigt das Tier ohne Hut. Erst „Gotowe“ speichert. „Anuluj“ oder eine vertikale Wischgeste verwirft die Vorschau.

Der aktive Eintrag `hat` bleibt ein Byte. Die Werte 0 und 1 behalten ihre alte Bedeutung (kein Hut und Strohhut). Im Team belegen die IDs die Bits 3 bis 5 der Slot-Flags. Größe und Version der Slots bleiben gleich. Der ältere Browser-Export enthält weder die Teamplätze noch den Hut. Er ersetzt keine Sicherung der NVS-Partition.

## Fangspiel

![Der Ring wächst und schrumpft](pocket/Lapanie.png)

Nach der Auswahl „ZLAP“ wächst der Ring zwei Sekunden lang und schrumpft anschließend zwei Sekunden. Er erreicht die Mitte des Zielbereichs nach einer und nach drei Sekunden. Wer den ersten Durchgang nur beobachtet, kann beim zweiten tippen. In den ersten 400 ms werden Berührungen ignoriert. Anschließend entscheidet der erste neue Kontakt, unabhängig von seiner Position. Das Spiel wertet den zuletzt dargestellten Ring aus. Der helle Balken „TERAZ!“ und ein Ton markieren das Zeitfenster. Beide Ränder zählen. Ohne Berührung endet die Runde nach genau 4000 ms.

Die Wildnis enthält die Seltenheiten `R_COMUN` und `R_RARO`. Der Zielradius beträgt 104 Pixel. Gewöhnliche Tiere haben eine Toleranz von 16 Pixeln (rund 750 ms pro Durchgang), seltene von 10 Pixeln (rund 480 ms pro Durchgang). Der Schrittbonus verlängert das Trefferfenster um bis zu sieben Prozent, ohne die Gesamtdauer zu verändern. Bei einem Treffer gibt es keinen weiteren Zufallswurf. Ein knapper Verlust erlaubt wie bisher einen Versuch ohne zusätzliche Pflegebelohnung. Ein Fehlversuch trägt nichts ins Fangregister ein.

[Weitere Spielansichten](pocket/pocket-screens.png) zeigen Pflege, Typenangriffe und die Auswahl nach dem Fang. Alle Bilder sind lokale Vorschauen des Renderers mit Beispieldaten.

[Vier Sekunden im Spieltempo](pocket/Pierscien.gif)

## Auswahl aus den Bällen

![Region, erster Partner, Team und Box mit Beispieldaten](pocket/Kulki.png)

Die vier Regionen zeigen ihre Starter. Ein Ball öffnet die Vorschau, erst „Wybieram“ bestätigt die Auswahl. „Krainy“ führt zur Regionswahl zurück. Diese Auswahl erscheint beim Spielstart ohne Partner.

Im Team steht der erste Ball für den aktiven Partner. Die fünf weiteren Plätze enthalten individuelle Tiere. „+“ zeigt einen freien Platz. „Wybieram“ tauscht den Partner, „Wypuść“ erfordert eine zweite Bestätigung. Die Box bleibt das Artenregister mit Sortierung, Seitenwechsel und Detailansicht. Sie enthält keine zusätzlichen Teamplätze.

## Weitere Spielseiten

![Menü, Hilfe, Tastatur, Pokédex, Schritte, Kampfwerte, Ausflug und Rucksack](pocket/Ekrany.png)

Die Vorschau verwendet Beispieldaten. Auf den Profilseiten wechseln die Pfeile unten die Seite. Wischen funktioniert weiterhin. „Wróć“ führt zurück. Im Pokédex wechseln die beiden oberen Tasten Region und Filter. Die Seitenzahl folgt der gefilterten Auswahl. Wer ein Tier in der Box öffnet, kehrt aus der Detailansicht zur selben Boxseite zurück.

Die Ausflugsseite trennt die Auswahl von Ort und Dauer vom Rucksack. Ein Tipp auf die Dauer startet wie bisher den Ausflug. „Otwórz plecak“ öffnet die Gegenstände. Die technischen Angaben stehen in den Einstellungen unter „O urządzeniu“. Die Hilfe erklärt auf acht Seiten die wichtigsten Aktionen.

Gemeinsame Tasten, Schriften und Seitenränder stehen in `pocket_pages.h`. Die PvP-Ansichten verwenden die gemeinsame Schrift und die bisherigen Aktionsfelder. Die Darstellung der Spielwelt und die Physik der Minispiele bleiben unabhängig von der Navigation.

## Bedienung für Kinder

![Startseite, Spielemenü, Regeln, Putzen, Pause, Elemente-Quiz, Boxsack und Ergebnis](pocket/Play.png)

Regeln für jede Seite und jedes Minispiel:

- **Tippen verzeiht.** Bis 70 px Verrutschen und bis 4 s Druck bleibt es ein Tipp an der Stelle, an der der Finger aufsetzte. Erst ein klarer Weg ist ein Wischen (`touch_input.h`). Einzelne verlorene Messwerte des Controllers trennen eine Geste nicht.
- **Knapp daneben zählt.** Raster und Reihen fragen `pages::hit` oder `nearest`: Ein Druck bis 10 px neben einer Taste gehört der nächsten. Die untere Leiste reagiert auf ganzer Fläche. Flucht, Freilassen und andere endgültige Schritte behalten ihre genaue Fläche.
- **Sofort sichtbar.** Außerhalb der Spiele zeigt ein Ring den Finger, nach dem Loslassen wird sofort neu gezeichnet. Ein Finger, der beim Seitenwechsel noch liegt, drückt auf der neuen Seite nichts.
- **Gleicher Ablauf.** Alle Minispiele laufen in `training::Round`: Regeln und START, Spiel, Pause, Ergebnis mit Sternen, „Jeszcze raz“, „Wróć“ ins Spielemenü. Die Pausentaste liegt immer unten in der Mitte. Nach der Pause zählt das Spiel von 3 herunter. Wer den Bildschirm ausschaltet, pausiert.
- **Kein versehentliches Verlassen.** Das Spielemenü schließt nur „Wróć“. Im Entscheidungsdialog zählt ein Druck neben die Tasten nicht als Antwort.

- **Die Entwicklung fragt einmal.** Nach „Form behalten“ kommt die große Frage für diese Form nicht wieder. Über Freude bleibt eine kleine rote Taste EVO, auch nach einem Wechsel ins Team oder in die Box (`SLOT_FLAG_KEEP_FORM`). Beim Tausch entscheidet der neue Besitzer neu. Fehlen nur noch Bindung oder Pflege, erscheint ebenfalls nur die kleine Taste; ein Druck nennt den Grund.
- **Kein Tipp kostet ein Tier.** Ein vernachlässigtes Tier bittet um Futter und läuft nicht mehr weg. Freilassen verlangt weiterhin langes Halten.

Rekorde und Belohnungen nutzen dieselben Felder wie bisher, alte Spielstände bleiben gültig.

## Lokaler Katalog

Die internen Nummern 1–395 bleiben erhalten, insbesondere Froakie als 387. Neue Einträge folgen der festen Reihenfolge in `tools/regions.csv`. Die Anzeige und Regionsfilter verwenden die nationale Nummer. Hisui verwendet die drei bereits vorhandenen Grundformen. Fehlende Grafiken und alternative Formen sind keine separaten Arten. Bei fehlender Vorstufe sowie bei Feelinara bleibt die direkte Begegnung möglich.

Mit `python3 tools/gen_dex.py` lässt sich der Katalog erzeugen. Die Metadaten stammen aus [PokéAPI](https://github.com/PokeAPI/pokeapi/tree/master/data/v2/csv). Für den lokalen Build `python3 tools/pack_regions.py /pfad/zur/sdcard /tmp/regionen` auf den eigenen Verzeichnissen mons und all ausführen. Die erzeugte graphics.bin (höchstens 4 MB, Adresse 0x710000) enthält Miniaturen sowie Stehen, Gehen und Schlafen für Geräte ohne SD. Arten ohne Geh- oder Schlafanimation hüpfen bzw. atmen mit dem Standbild (`firmware/ui/pet_motion.h`). Für zusätzliche Animationen können die Dateien r984_*.bin und r984.idx nach /mons auf die SD kopiert werden. Die Indexdatei zuletzt übertragen. Keine bestehenden Dateien ersetzen. Alte Geräte mit kleineren Katalogen dürfen nach dem Upgrade keine erweiterten Spielstände schreiben.
