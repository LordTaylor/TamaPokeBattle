#pragma once
#include "i18n.h"

// Teksty przygody i wspolnej gry. Kolejnosc jezykow jak w Lang: ES EN FR DE IT PT PL.
// Angielski jest wzorem; te same znaczniki %u %s musza byc w kazdym jezyku (pilnuje tego world_text_tests).
#define WORLD_TEXTS(X) \
  X(W_NO_SPACE, "Equipo y caja llenos", "Team and box full", "Equipe et boite pleines", "Team und Box voll", "Squadra e box pieni", "Equipa e caixa cheias", "Drużyna i pudełko pełne") \
  X(W_BOX_SPACE, "Caja llena. Saca uno", "Box full. Take one out", "Boite pleine. Retire un ami", "Box voll. Nimm eins heraus", "Box pieno. Ritirane uno", "Caixa cheia. Retira um", "Pełne pudełko. Wyjmij stworka") \
  X(W_EMPTY_RESERVE, "No hay reservas", "No reserves yet", "Pas de reserves", "Keine Reserve", "Nessuna riserva", "Sem reservas", "Nie masz jeszcze rezerwy") \
  X(W_PICK_RESERVE, "Elige una reserva", "Pick a reserve", "Choisis une reserve", "Waehle eine Reserve", "Scegli una riserva", "Escolhe uma reserva", "Wybierz kulkę z rezerwy") \
  X(W_ACTIVE_FIRST, "Cambia al activo en Equipo", "Switch your active pet in Team", "Change le meneur dans Equipe", "Aktives Tier im Team wechseln", "Cambia il primo in Squadra", "Troca o ativo na equipa", "Zmień aktywnego w Drużynie") \
  X(W_FREE_SLOT, "Haz sitio", "Make room", "Faire place", "Platz machen", "Fai spazio", "Abrir lugar", "Zrób miejsce") \
  X(W_TO_TEAM, "Al equipo", "To team", "En equipe", "Ins Team", "In squadra", "Na equipa", "Do drużyny") \
  X(W_TO_BOX, "A la caja", "To box", "En boite", "Zur Box", "Nel box", "Na caixa", "Do pudełka") \
  X(W_FROM_TEAM, "Del equipo", "From team", "De l'equipe", "Vom Team", "Da squadra", "Da equipa", "Z drużyny") \
  X(W_ADVENTURE, "Aventura", "Adventure", "Aventure", "Abenteuer", "Avventura", "Aventura", "Przygoda") \
  X(W_TRAVEL, "Viaje", "Travel", "Voyage", "Reise", "Viaggio", "Viagem", "Podróż") \
  X(W_INCUBATOR, "Incubadora", "Incubator", "Couveuse", "Brutkasten", "Incubatrice", "Incubadora", "Inkubator") \
  X(W_LEAGUE, "Liga", "League", "Ligue", "Liga", "Lega", "Liga", "Liga") \
  X(W_ALBUM, "Album", "Album", "Album", "Album", "Album", "Album", "Album") \
  X(W_TOGETHER, "Juntos", "Together", "Ensemble", "Zusammen", "Insieme", "Juntos", "Razem") \
  X(W_EVERYWHERE, "Todas las regiones", "All regions", "Toutes les regions", "Alle Regionen", "Tutte le regioni", "Todas as regioes", "Wszystkie krainy") \
  X(W_FOUND_FMT, "Vistos: %u de %u", "Found: %u of %u", "Trouves : %u sur %u", "Entdeckt: %u von %u", "Trovati: %u di %u", "Achados: %u de %u", "Odkryte: %u z %u") \
  X(W_NEXT_FMT, "Encuentro en %u pasos", "Next meeting: %u steps", "Rencontre : %u pas", "Treffen in %u Schritten", "Incontro tra %u passi", "Encontro em %u passos", "Do spotkania: %u kroków") \
  X(W_NEARBY, "Hay alguien cerca", "Someone is nearby", "Quelqu'un est proche", "Jemand ist in der Naehe", "C'e qualcuno vicino", "Ha alguem perto", "Ktoś jest w pobliżu") \
  X(W_GO, "Viajar aqui", "Travel here", "Partir ici", "Hierhin reisen", "Vai qui", "Viajar aqui", "Wyrusz tutaj") \
  X(W_HERE, "Estas aqui", "You are here", "Tu es ici", "Du bist hier", "Sei qui", "Estas aqui", "Jesteś tutaj") \
  X(W_CLEAR, "Tiempo tranquilo", "Calm weather", "Temps calme", "Ruhiges Wetter", "Tempo calmo", "Tempo calmo", "Spokojna pogoda") \
  X(W_SUN, "Sol: fuego y planta", "Sun: fire and grass", "Soleil : feu et plante", "Sonne: Feuer, Pflanze", "Sole: fuoco ed erba", "Sol: fogo e planta", "Słońce: ogień i trawa") \
  X(W_RAIN, "Lluvia: agua y rayo", "Rain: water, electric", "Pluie : eau, electrik", "Regen: Wasser, Elektro", "Pioggia: acqua, elettro", "Chuva: agua, eletrico", "Deszcz: woda i prąd") \
  X(W_WIND, "Viento: volador, dragon", "Wind: flying, dragon", "Vent : vol et dragon", "Wind: Flug und Drache", "Vento: volante, drago", "Vento: voador, dragao", "Wiatr: lot i smok") \
  X(W_CHAIN_FMT, "Serie: %s x%u", "Streak: %s x%u", "Serie : %s x%u", "Serie: %s x%u", "Serie: %s x%u", "Serie: %s x%u", "Seria: %s x%u") \
  X(W_EGG_PICK, "Elige un paseo", "Pick a walk", "Choisis une marche", "Waehle einen Spaziergang", "Scegli una camminata", "Escolhe um passeio", "Wybierz długość spaceru") \
  X(W_EGG_HINT, "Mas pasos, mas raro", "More steps, rarer egg", "Plus de pas, plus rare", "Mehr Schritte, seltener", "Piu passi, piu raro", "Mais passos, mais raro", "Więcej kroków, rzadsze jajko") \
  X(W_STEPS_FMT, "%u pasos", "%u steps", "%u pas", "%u Schritte", "%u passi", "%u passos", "%u kroków") \
  X(W_LEFT_FMT, "Faltan %u pasos", "%u steps to go", "Encore %u pas", "Noch %u Schritte", "Ancora %u passi", "Faltam %u passos", "Jeszcze %u kroków") \
  X(W_EGG_READY, "El huevo esta listo", "The egg is ready", "L'oeuf est pret", "Das Ei ist bereit", "L'uovo e pronto", "O ovo esta pronto", "Jajko jest gotowe") \
  X(W_HATCH, "Abrir", "Hatch", "Eclore", "Schluepfen", "Schiudi", "Chocar", "Wykluj") \
  X(W_IN_TEAM, "Esta en el equipo", "Joined your team", "Dans ton equipe", "Ist jetzt im Team", "E nella squadra", "Esta na equipa", "Jest już w drużynie") \
  X(W_IN_BOX, "Esta en la Pokebox", "Waits in the Pokebox", "Attend dans la Pokebox", "Wartet in der Pokebox", "Aspetta nella Pokebox", "Espera na Pokebox", "Czeka w Pokéboxie") \
  X(W_NO_ROOM, "Sin sitio: libera un hueco", "No room: free a slot", "Pas de place : libere-la", "Kein Platz: raeume auf", "Niente posto: liberane uno", "Sem lugar: liberta um", "Brak miejsca, zwolnij kulkę") \
  X(W_HELPS_FMT, "Ayuda: %s", "Good choice: %s", "Bon choix : %s", "Gute Wahl: %s", "Aiuta: %s", "Ajuda: %s", "Pomoże żywioł: %s") \
  X(W_MIXED, "Equipo variado", "Mixed team", "Equipe variee", "Gemischtes Team", "Squadra mista", "Equipa variada", "Różne żywioły") \
  X(W_HAVE_BADGE, "Ya tienes la medalla", "You have this badge", "Badge deja gagne", "Orden schon gewonnen", "Hai gia la medaglia", "Ja tens a insignia", "Masz już tę odznakę") \
  X(W_FINAL, "Final", "Final", "Finale", "Finale", "Finale", "Final", "Finał") \
  X(W_FINAL_LOCK, "Gana las 8 medallas", "Win all 8 badges first", "Gagne les 8 badges", "Gewinne erst 8 Orden", "Vinci le 8 medaglie", "Ganha as 8 insignias", "Najpierw zdobądź 8 odznak") \
  X(W_BADGE_WON, "Nueva medalla!", "New badge!", "Nouveau badge !", "Neuer Orden!", "Nuova medaglia!", "Nova insignia!", "Nowa odznaka!") \
  X(W_CHAMPION, "Campeon de la liga!", "League champion!", "Champion de la ligue !", "Liga-Champion!", "Campione della lega!", "Campeao da liga!", "Mistrzostwo ligi!") \
  X(W_ROUND_FMT, "Rival %u de %u", "Rival %u of %u", "Rival %u sur %u", "Gegner %u von %u", "Rivale %u di %u", "Rival %u de %u", "Rywal %u z %u") \
  X(W_A_NEW, "Especie nueva", "New species", "Nouvelle espece", "Neue Art", "Nuova specie", "Nova especie", "Nowy gatunek") \
  X(W_A_SHINY, "Shiny!", "Shiny!", "Shiny !", "Shiny!", "Shiny!", "Shiny!", "Shiny!") \
  X(W_A_HATCH, "Nacido", "Hatched", "Eclos", "Geschluepft", "Nato", "Nascido", "Wykluty") \
  X(W_A_EVOLVE, "Evolucion", "Evolved", "Evolution", "Entwicklung", "Evoluzione", "Evolucao", "Ewolucja") \
  X(W_A_BADGE, "Medalla", "Badge", "Badge", "Orden", "Medaglia", "Insignia", "Odznaka") \
  X(W_A_CHAMPION, "Liga ganada", "League won", "Ligue gagnee", "Liga gewonnen", "Lega vinta", "Liga ganha", "Wygrana liga") \
  X(W_A_TRADE, "Intercambio", "Trade", "Echange", "Tausch", "Scambio", "Troca", "Wymiana") \
  X(W_A_RAID, "Incursion", "Raid", "Raid", "Raid", "Raid", "Raide", "Rajd") \
  X(W_A_GIFT, "Regalo", "Gift", "Cadeau", "Geschenk", "Regalo", "Presente", "Prezent") \
  X(W_A_GOAL, "Meta lograda", "Goal reached", "But atteint", "Ziel erreicht", "Obiettivo raggiunto", "Meta alcancada", "Cel zdobyty") \
  X(W_ALBUM_EMPTY, "Aqui iran tus aventuras", "Your adventures go here", "Tes aventures seront ici", "Hier landen Abenteuer", "Qui le tue avventure", "Aqui ficam as aventuras", "Tu trafią twoje przygody") \
  X(W_GOALS, "Metas", "Goals", "Buts", "Ziele", "Obiettivi", "Metas", "Cele") \
  X(W_G_DEX10, "10 especies", "10 species", "10 especes", "10 Arten", "10 specie", "10 especies", "10 gatunków") \
  X(W_G_DEX50, "50 especies", "50 species", "50 especes", "50 Arten", "50 specie", "50 especies", "50 gatunków") \
  X(W_G_DEX150, "150 especies", "150 species", "150 especes", "150 Arten", "150 specie", "150 especies", "150 gatunków") \
  X(W_G_STEPS10, "10 000 pasos", "10,000 steps", "10 000 pas", "10.000 Schritte", "10.000 passi", "10 000 passos", "10 000 kroków") \
  X(W_G_STEPS50, "50 000 pasos", "50,000 steps", "50 000 pas", "50.000 Schritte", "50.000 passi", "50 000 passos", "50 000 kroków") \
  X(W_G_REGIONS, "Captura en 5 regiones", "Catch in 5 regions", "Capture en 5 regions", "Fang in 5 Regionen", "Cattura in 5 regioni", "Captura em 5 regioes", "Złap w 5 krainach") \
  X(W_G_STREAK, "7 dias de cuidados", "7 days of care", "7 jours de soins", "7 Tage Pflege", "7 giorni di cure", "7 dias de cuidados", "7 dni opieki z rzędu") \
  X(W_G_BOND, "Vinculo completo", "Full bond", "Lien complet", "Volle Bindung", "Legame completo", "Laco completo", "Pełna więź") \
  X(W_G_HATCH, "Abre 5 huevos", "Hatch 5 eggs", "5 oeufs eclos", "5 Eier ausbrueten", "Schiudi 5 uova", "Choca 5 ovos", "Wykluj 5 jajek") \
  X(W_G_SHINY, "Encuentra un Shiny", "Find a Shiny", "Trouve un Shiny", "Finde ein Shiny", "Trova uno Shiny", "Encontra um Shiny", "Znajdź Shiny") \
  X(W_G_BADGES, "4 medallas", "4 badges", "4 badges", "4 Orden", "4 medaglie", "4 insignias", "4 odznaki") \
  X(W_G_CHAMPION, "Gana la liga", "Win the league", "Gagne la ligue", "Gewinne die Liga", "Vinci la lega", "Ganha a liga", "Wygraj ligę") \
  X(W_NEXT_GOAL, "La meta mas cercana", "Closest goal", "But le plus proche", "Naechstes Ziel", "Obiettivo vicino", "Meta mais proxima", "Najbliższy cel") \
  X(W_GOOD_BALL, "Buena ball", "Good ball", "Bonne ball", "Guter Ball", "Buona ball", "Boa ball", "Dobra kula") \
  X(W_GREAT_BALL, "Super ball", "Great ball", "Super ball", "Superball", "Super ball", "Super ball", "Super kula") \
  X(W_TREAT, "Golosina", "Treat", "Friandise", "Leckerli", "Dolcetto", "Petisco", "Przysmak") \
  X(W_STONE, "Piedra evolutiva", "Evolution stone", "Pierre evolution", "Evolutionsstein", "Pietra evolutiva", "Pedra evolutiva", "Kamień ewolucji") \
  X(W_BASIC_BALL, "Ball normal", "Basic ball", "Ball normale", "Normaler Ball", "Ball normale", "Ball normal", "Zwykła kula") \
  X(W_MORE, "Mas objetos", "More items", "Autres objets", "Mehr Sachen", "Altri oggetti", "Mais itens", "Więcej rzeczy") \
  X(W_AUTO_BALL, "Se usa al capturar", "Used when catching", "Sert a la capture", "Beim Fangen benutzen", "Si usa per catturare", "Usa-se ao capturar", "Wybierzesz ją przy łapaniu") \
  X(W_NOT_NOW, "Ahora no hace falta", "Not needed right now", "Inutile maintenant", "Gerade nicht noetig", "Ora non serve", "Agora nao e preciso", "Teraz nie jest potrzebne") \
  X(W_BOTH_PICK, "Elegid lo mismo los dos", "Pick the same on both", "Choisissez pareil", "Waehlt beide dasselbe", "Scegliete lo stesso", "Escolham o mesmo", "Wybierzcie to samo na obu") \
  X(W_TRUST, "Juega con quien conoces", "Play with people you know", "Joue avec des proches", "Spiele mit Bekannten", "Gioca con chi conosci", "Joga com quem conheces", "Graj z kimś, kogo znasz") \
  X(W_SEARCHING, "Buscando...", "Searching...", "Recherche...", "Suche...", "Ricerca...", "A procurar...", "Szukam...") \
  X(W_CODE_FMT, "Codigo %04u", "Code %04u", "Code %04u", "Code %04u", "Codice %04u", "Codigo %04u", "Kod %04u") \
  X(W_COMPARE, "Comparad los codigos", "Compare both codes", "Comparez les codes", "Vergleicht die Codes", "Confrontate i codici", "Comparem os codigos", "Porównajcie kody") \
  X(W_READY, "Listo", "Ready", "Pret", "Bereit", "Pronto", "Pronto", "Gotowe") \
  X(W_WAITING, "Esperando al otro", "Waiting for the other", "En attente de l'autre", "Warte auf die andere Seite", "In attesa dell'altro", "A espera do outro", "Czekam na drugą osobę") \
  X(W_CANCELLED, "Cancelado", "Cancelled", "Annule", "Abgebrochen", "Annullato", "Cancelado", "Anulowano") \
  X(W_LOST, "Conexion perdida", "Connection lost", "Connexion perdue", "Verbindung verloren", "Connessione persa", "Ligacao perdida", "Utracono połączenie") \
  X(W_UPDATE, "Actualizad los dos juegos", "Update both games", "Mettez les jeux a jour", "Beide Spiele updaten", "Aggiornate i giochi", "Atualizem os jogos", "Zaktualizujcie obie gry") \
  X(W_GIVE, "Das", "You give", "Tu donnes", "Du gibst", "Dai", "Das", "Dajesz") \
  X(W_GET, "Recibes", "You get", "Tu recois", "Du bekommst", "Ricevi", "Recebes", "Dostajesz") \
  X(W_GIFT_USED, "Otro regalo manana", "Next gift tomorrow", "Prochain cadeau demain", "Morgen wieder", "Prossimo regalo domani", "Novo presente amanha", "Następny prezent jutro") \
  X(W_BAG_FULL, "La mochila esta llena", "Your bag is full", "Le sac est plein", "Der Beutel ist voll", "Lo zaino e pieno", "A mochila esta cheia", "W plecaku nie ma miejsca") \
  X(W_RAID_WON, "Jefe vencido!", "Boss defeated!", "Boss vaincu !", "Boss besiegt!", "Boss sconfitto!", "Chefe vencido!", "Boss pokonany!") \
  X(W_RAID_LOST, "Gano el jefe. Otra vez!", "The boss won. Try again!", "Le boss gagne. Encore !", "Boss gewinnt. Nochmal!", "Vince il boss. Riprova!", "O chefe ganhou. De novo!", "Boss wygrał. Jeszcze raz!") \
  X(W_YOUR_MOVE, "Tu turno", "Your move", "A toi", "Du bist dran", "Tocca a te", "A tua vez", "Twój ruch") \
  X(W_KO, "Descansa", "Resting", "Se repose", "Ruht sich aus", "Riposa", "Descansa", "Odpoczywa") \
  X(W_EXTRAS, "Accesorios", "Extras", "Accessoires", "Extras", "Accessori", "Acessorios", "Dodatki") \
  X(W_C_NONE, "Sin accesorio", "No extra", "Sans accessoire", "Kein Extra", "Senza accessorio", "Sem acessorio", "Bez dodatku") \
  X(W_C_FLOWER, "Flor", "Flower", "Fleur", "Blume", "Fiore", "Flor", "Kwiatek") \
  X(W_C_FLAG, "Bandera", "Flag", "Drapeau", "Fahne", "Bandiera", "Bandeira", "Chorągiewka") \
  X(W_C_BALLOON, "Globo", "Balloon", "Ballon", "Ballon", "Palloncino", "Balao", "Balonik") \
  X(W_C_STAR, "Estrella", "Star", "Etoile", "Stern", "Stella", "Estrela", "Gwiazdka") \
  X(W_C_BOW, "Lazo", "Bow", "Noeud", "Schleife", "Fiocco", "Laco", "Kokarda") \
  X(W_C_GLASSES, "Gafas", "Glasses", "Lunettes", "Brille", "Occhiali", "Oculos", "Okulary") \
  X(W_UNLOCK_FMT, "Meta: %s", "Goal: %s", "But : %s", "Ziel: %s", "Obiettivo: %s", "Meta: %s", "Cel: %s") \
  X(W_NO_GRAPHICS, "Faltan graficos: reinstala", "Graphics missing: reinstall", "Images absentes : reinstalle", "Grafik fehlt: neu installieren", "Grafica assente: reinstalla", "Faltam graficos: reinstala", "Brak grafik: zainstaluj ponownie") \
  X(W_RECENT, "Nuevos", "Newest", "Recents", "Neueste", "Recenti", "Novos", "Nowe") \
  X(W_SPECIES, "Especies", "Species", "Especes", "Arten", "Specie", "Especies", "Gatunki") \
  X(W_RUN_GAME, "Carrera", "Wild Run", "Course", "Waldlauf", "Corsa", "Corrida", "Dziki bieg") \
  X(W_RAIN_GAME, "Bayas", "Berry Rain", "Baies", "Beerenregen", "Bacche", "Frutinhas", "Deszcz jagód") \
  X(W_GUARD_GAME, "Salva el huevo", "Egg Guard", "Protege l'oeuf", "Ei retten", "Salva l'uovo", "Salva o ovo", "Obroń jajko") \
  X(W_JUMP, "Toca para saltar", "Tap to jump", "Touche pour sauter", "Tippen zum Springen", "Tocca per saltare", "Toca para saltar", "Dotknij, żeby skoczyć") \
  X(W_ROCK, "Salta rocas y troncos", "Jump over rocks and logs", "Evite pierres et troncs", "Spring ueber Stein und Holz", "Salta sassi e tronchi", "Salta pedras e troncos", "Przeskakuj skały i pieńki") \
  X(W_TILT, "Inclina o desliza", "Tilt or slide to catch", "Incline ou glisse", "Kippen oder wischen", "Inclina o scorri", "Inclina ou desliza", "Przechylaj lub przesuwaj palec") \
  X(W_BAD_FRUIT, "Evita la X", "Avoid fruit marked X", "Evite les X", "Meide Fruechte mit X", "Evita la X", "Evita o X", "Omijaj jagody z X") \
  X(W_BLOCK, "Bloquea las rocas", "Block the rocks", "Bloque les rochers", "Stoppe die Steine", "Ferma i sassi", "Bloqueia as pedras", "Zatrzymaj kamienie") \
  X(W_SLIDE, "Gira el escudo con el dedo", "Slide around the egg", "Glisse autour de l'oeuf", "Finger um das Ei bewegen", "Gira intorno all'uovo", "Desliza em volta do ovo", "Przesuwaj tarczę wokół jajka") \
  X(W_RETRY_GAME, "Otra vez", "Play again", "Rejouer", "Nochmal", "Ancora", "Outra vez", "Jeszcze raz") \
  X(W_SNACKS, "Menu", "Snack time", "Gouter", "Imbiss", "Merenda", "Lanche", "Co podać?") \
  X(W_BERRIES, "Bayas y dulce", "Berries & candy", "Baies et bonbon", "Beeren & Bonbon", "Bacche e dolci", "Frutas e doce", "Jagody i cukierek") \
  X(W_SWEET, "Caramelo", "Candy", "Bonbon", "Bonbon", "Caramella", "Doce", "Cukierek") \
  X(W_MUFFIN, "Magdalena", "Muffin", "Muffin", "Muffin", "Muffin", "Bolinho", "Muffinka") \
  X(W_WATER_DRINK, "Agua", "Water", "Eau", "Wasser", "Acqua", "Agua", "Woda") \
  X(W_SATIETY, "Comida", "Food", "Repas", "Futter", "Cibo", "Comida", "Sytość") \
  X(W_FUN, "Alegria", "Joy", "Joie", "Freude", "Gioia", "Alegria", "Radość") \
  X(W_POWER_FOOD, "Energia", "Energy", "Energie", "Energie", "Energia", "Energia", "Energia") \
  X(W_ASLEEP, "Duerme. Despiertalo antes", "Asleep. Wake it up first", "Il dort. Reveille-le", "Schlaeft. Erst wecken", "Dorme. Prima sveglialo", "Dorme. Acorda-o primeiro", "Śpi. Najpierw go obudź") \
  X(W_TRADE_ALONE, "Sin amigo? Manten para salir", "No friend? Hold to leave", "Sans ami ? Maintiens", "Kein Freund da? Halten", "Senza amico? Tieni premuto", "Sem amigo? Mantem premido", "Nie ma kolegi? Przytrzymaj") \
  X(W_TOO_TIRED, "Poca energia. A dormir!", "Low energy. Time to sleep!", "Peu d'energie. Au dodo !", "Wenig Energie. Ab ins Bett!", "Poca energia. A nanna!", "Pouca energia. Vai dormir!", "Mało energii. Czas na sen!") \
  X(W_THROW_COST_FMT, "Lanzar: energia -%u", "Throw: energy -%u", "Lancer : energie -%u", "Wurf: Energie -%u", "Lancio: energia -%u", "Lancar: energia -%u", "Rzut: energia -%u") \
  X(W_MASS, "Peso", "Weight", "Poids", "Gewicht", "Peso", "Peso", "Waga") \
  X(W_DIFFICULTY, "Dificultad", "Difficulty", "Difficulté", "Schwierigkeit", "Difficoltà", "Dificuldade", "Poziom trudności") \
  X(W_VERY_EASY, "Muy facil", "Very easy", "Tres facile", "Sehr leicht", "Molto facile", "Muito facil", "Bardzo łatwy") \
  X(W_EASY, "Fácil", "Easy", "Facile", "Leicht", "Facile", "Fácil", "Łatwy") \
  X(W_NORMAL, "Normal", "Normal", "Normal", "Normal", "Normale", "Normal", "Średni") \
  X(W_HARD, "Difícil", "Hard", "Difficile", "Schwer", "Difficile", "Difícil", "Trudny") \
  X(W_CHESS, "Ajedrez", "Chess", "Echecs", "Schach", "Scacchi", "Xadrez", "Szachy") \
  X(W_THINKING, "Pensando...", "Thinking...", "Reflexion...", "Ich denke...", "Sto pensando...", "A pensar...", "Myślę...") \
  X(W_CHECK, "Jaque!", "Check!", "Echec !", "Schach!", "Scacco!", "Xeque!", "Szach!") \
  X(W_MATE, "Jaque mate", "Checkmate", "Echec et mat", "Schachmatt", "Scacco matto", "Xeque-mate", "Szach-mat") \
  X(W_STALEMATE, "Rey ahogado", "Stalemate", "Pat", "Patt", "Stallo", "Rei afogado", "Pat") \
  X(W_REPEATED, "Posicion repetida 3 veces", "Same position 3 times", "Position repetee 3 fois", "Stellung 3-mal wiederholt", "Posizione ripetuta 3 volte", "Posicao repetida 3 vezes", "Trzy razy ta sama pozycja") \
  X(W_FIFTY_MOVES, "50 jugadas sin captura", "50 moves without a capture", "50 coups sans prise", "50 Zuege ohne Schlagen", "50 mosse senza catture", "50 lances sem captura", "50 ruchów bez bicia") \
  X(W_FEW_PIECES, "Faltan piezas para el mate", "Too few pieces to mate", "Trop peu de pieces", "Zu wenig Figuren", "Pochi pezzi per il matto", "Poucas pecas para o mate", "Za mało figur do mata") \
  X(W_CHESS_WON, "Has ganado!", "You win!", "Tu as gagne !", "Gewonnen!", "Hai vinto!", "Ganhaste!", "Wygrana!") \
  X(W_CHESS_DRAW, "Tablas", "Draw", "Partie nulle", "Remis", "Patta", "Empate", "Remis") \
  X(W_CHESS_LOST, "Has perdido", "You lost", "Tu as perdu", "Verloren", "Hai perso", "Perdeste", "Przegrana") \
  X(W_PROMOTE, "Elige una pieza", "Pick a piece", "Choisis une piece", "Waehle eine Figur", "Scegli un pezzo", "Escolhe uma peca", "Wybierz figurę") \
  X(W_LEAVE_CHESS, "Dejar la partida?", "Leave this game?", "Quitter la partie ?", "Partie verlassen?", "Lasciare la partita?", "Deixar a partida?", "Zakończyć partię?") \
  X(W_NOT_SAVED, "No se guarda", "It is not saved", "Elle sera perdue", "Sie wird nicht gespeichert", "Non viene salvata", "Nao fica guardada", "Gra jej nie zapisze") \
  X(W_CONTINUE, "Seguir", "Continue", "Continuer", "Weiter", "Avanti", "Continuar", "Dalej") \
  X(W_TWO_PLAYERS, "2 jugadores", "2 players", "2 joueurs", "2 Spieler", "2 giocatori", "2 jogadores", "2 graczy") \
  X(W_THEIR_MOVE, "Turno del rival", "Their move", "Tour de l'autre", "Gegner am Zug", "Mossa rivale", "Vez do rival", "Ruch rywala") \
  X(W_GAVE_UP, "El rival se ha rendido", "The other side gave up", "L'autre a abandonne", "Gegner gibt auf", "L'altro ha abbandonato", "O rival desistiu", "Rywal się poddał") \
  X(W_LEAVER_LOSES, "Pierdes la partida", "You will lose it", "Tu perdras la partie", "Du verlierst sie dann", "Perderai la partita", "Vais perder a partida", "To będzie twoja przegrana") \
  X(W_ENDLESS, "Sin fin", "Endless", "Sans fin", "Endlos", "Infinita", "Sem fim", "Bez końca") \
  X(W_ENDLESS_HINT, "Cada vez mas rapido", "Faster and faster", "De plus en plus vite", "Immer schneller", "Sempre piu veloce", "Cada vez mais rapido", "Coraz szybciej i trudniej") \
  X(W_CLEAN_GAME, "Limpieza", "Clean Up", "Nettoyage", "Putzen", "Pulizia", "Limpeza", "Sprzątanie") \
  X(W_CLEAN_HOW, "Toca las manchas", "Tap the dirty spots", "Touche les taches", "Tippe auf die Flecken", "Tocca le macchie", "Toca nas manchas", "Dotykaj brudnych plam") \
  X(W_CLEAN_HINT, "Fuera de ellas pierdes vida", "A miss costs a heart", "A cote, tu perds un coeur", "Daneben kostet ein Herz", "Se sbagli perdi un cuore", "Se falhas perdes um coracao", "Pudło zabiera serduszko") \
  X(W_TYPES_GAME, "Elementos", "Elements", "Elements", "Elemente", "Elementi", "Elementos", "Żywioły") \
  X(W_TYPES_HOW, "Quien le gana?", "What beats it?", "Qui le bat ?", "Was schlaegt es?", "Chi lo batte?", "Quem lhe ganha?", "Co go pokona?") \
  X(W_TYPES_HINT, "Elige una de tres respuestas", "Pick one of three answers", "Choisis parmi trois reponses", "Waehle eine von drei Antworten", "Scegli una di tre risposte", "Escolhe uma de tres respostas", "Wybierz jedną z trzech odpowiedzi") \
  X(W_SACK_GAME, "Saco de boxeo", "Punch Bag", "Sac de frappe", "Boxsack", "Sacco da boxe", "Saco de boxe", "Worek treningowy") \
  X(W_SACK_HOW, "Toca muy rapido", "Tap as fast as you can", "Touche tres vite", "Tippe so schnell du kannst", "Tocca piu veloce che puoi", "Toca o mais rapido que puderes", "Stukaj jak najszybciej") \
  X(W_SACK_HINT, "Tienes 10 segundos", "You have 10 seconds", "Tu as 10 secondes", "Du hast 10 Sekunden", "Hai 10 secondi", "Tens 10 segundos", "Masz 10 sekund") \
  X(W_PAUSE, "Pausa", "Paused", "Pause", "Pause", "Pausa", "Pausa", "Przerwa") \
  X(W_RESUME, "Seguir", "Keep playing", "Continuer", "Weiter", "Continua", "Continuar", "Gram dalej") \
  X(W_BOAT_GAME, "Barco", "River Rush", "Bateau", "Flussfahrt", "Barca", "Barco", "Rejs") \
  X(W_STEER, "Toca izquierda o derecha", "Tap left or right to steer", "Touche a gauche ou a droite", "Links oder rechts tippen", "Tocca a sinistra o destra", "Toca a esquerda ou direita", "Dotykaj z lewej lub prawej") \
  X(W_AVOID_ROCKS, "Esquiva las rocas", "Steer around the rocks", "Evite les rochers", "Weiche den Felsen aus", "Evita gli scogli", "Desvia das rochas", "Omijaj skały") \
  X(W_DO_TRADE, "Cambiar", "Trade", "Echanger", "Tauschen", "Scambia", "Trocar", "Wymień")

enum WorldText : uint8_t {
#define X(id, ...) id,
  WORLD_TEXTS(X)
#undef X
  W_COUNT
};

inline const char *worldText(WorldText id, uint8_t lang) {
  static const char *const rows[W_COUNT][LANG_COUNT] = {
#define X(id, ...) { __VA_ARGS__ },
    WORLD_TEXTS(X)
#undef X
  };
  return rows[id < W_COUNT ? id : 0][lang < LANG_COUNT ? lang : (uint8_t)LANG_EN];
}
inline const char *W(WorldText id) { return worldText(id, gLang); }
