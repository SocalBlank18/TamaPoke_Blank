#include "i18n.h"
#include "nature.h"
#include "ability_data.h"
#include <stdio.h>
#include "pet.h"        // MED_COUNT
#include <Preferences.h>

Lang gLang = LANG_DEFAULT;

// Tabla de cadenas [idioma][id]. Sin acentos ni enes: la fuente bitmap del
// firmware no los tiene (por eso el espanol ya iba "Esta", "bano", etc.).
static const char *const STRINGS[LANG_COUNT][STR_COUNT] = {
  // ---------------- ES ----------------
  {
    "Esta evolucionando!", "Nam nam!", "Le gusta!", "Tiene hambre!", "Necesita un bano!",
    "Esta agotado...", "Esta triste...", "Esta rellenito...", "Es SHINY!!", "Esta feliz",
    "GRACIAS! Hasta siempre", "Se ha escapado...", "Adios! Se despide...",
    "HUEVO", "Huevo legendario!?", "Huevo raro!", "Toca el huevo...", "Se mueve!", "Esta a punto!",
    "POKEDEX %u/%u",
    "%s%s Nv.%u",
    "Soltar a %s?", "SI", "NO",
    "%u GOLPES", "FUERZA +%u", "NUEVO RECORD!", "RECORD: %u", "APORREA RAPIDO!",
    "PUNTOS: %u", "Que felicidad!", "+felicidad",
    "AJUSTAR HORA", "HORA", "MIN", "desliza arriba: cancelar", "Idioma",
    "MEDALLA!", "GENIAL!", "RACHA %u DIAS!",
    "RACHA %u  rec %u", "VIN", "BAYA ???", "BAYA ROJA", "BAYA AZUL", "BAYA VERDE",
    "%s   EDAD %lud", "toca el nombre: renombrar",
    "COMBATE", "FUE", "DEF", "VEL", "PES", "ENTRENAR FUERZA",
    "MEDALLAS %d/%d", "toca: volver",
    "NOMBRE:", "toca para volver",
    "COM", "FEL", "ENE", "LIM",
    "REC %u",
    "PROGRESO", "Nv.%u", "%u min para Nv.%u", "EVOLUCION", "Forma final",
    "Listo para evolucionar!", "Sube todo a 40 para evolucionar",
    "Evoluciona en %u niv.", "Descuidos: %u",
    "SON ON", "SON OFF",
    "EVOLUCIONAR", "%s quiere decirte algo...", "%s se siente abandonado...",
    "Evolucionar?", "Mantener forma", "Despedirse?", "Despedirse", "Quedaros juntos",
    "Elige tu inicial",
    "Sin sprites", "Cargalos en la SD",
    "PS", "IV %u",
    "MENU", "AJUSTES", "CERRAR", "EQUIPO %u/6", "- vacio -", "%s se une al equipo!", "Equipo lleno: elige a quien sustituir", "Dejarlo ir",
    "STATS", "ENTRENAR", "FUERZA", "VELOCIDAD", "DEFENSA", "Sube sola si esta a gusto",
    "MOVIMIENTOS", "- vacio -", "Elige movimiento", "Toca para cambiar", "POT %u", "ESTADO",
    "%s quiere aprender", "No aprender",
    "%s usa %s", "Es muy eficaz!", "No es muy eficaz...", "No le afecta...",
    "%s ha fallado!", "Golpe critico!", "%s se debilita!", "Se ha herido!",
    "%s: %s", "PARALISIS", "QUEMADURA", "VENENO", "DORMIDO", "CONGELADO", "CONFUSION",
    "Has ganado!", "Has perdido...",
    "%s saca a %s", "Adelante, %s!", "GIMNASIOS", "MEDALLAS %u/8", "ENTRENADOR", "VELOCIDAD +%u", "toca: cambiar avatar", "%u en total", "NORMAL", "DIFICIL",
 "ELEGIDOS %u/%u", "LUCHAR", "BLOQUEADO", "POKEMON", "%s derrotado!", "MEDALLA NUEVA!", "VOL %u", "CAJA %u/%u", "cambiar con %s: elige hueco", "CAJA", "TRAER", "solo con un huevo", "COMBATE LAN", "CREAR", "UNIRSE", "buscando...", "listo!", "version distinta", "crear o unirse", "rival: %u mons", "el rival se fue", "esperando al rival...", "OTRA VEZ", "HUIR", "de que region viene el huevo", "%s +%u", "ya no puede entrenar mas", "ELIGE TU REGION", "RETIRAR", "Retirarla ya?", "la siguiente evoluciona un dia mas tarde", "evoluciona un dia mas tarde",   "FALTA PACK", "SOLTAR", "se va para siempre", "AL EQUIPO", "no se unira a tu equipo",
    "INTERCAMBIO", "TU", "toca para elegir", "esperando a %s", "%s dice que si!", "DESHACER", "guardando, no apagues", "%s es tuyo!", "intercambio cancelado",
    "abrid los dos esta pantalla", "uno eligio combate", "a medias con %s", "TERMINAR", "ABANDONAR", "SEGURO?", "el suyo podria perderse", "equipo y caja vacios", "haz sitio en la caja",
    "TORRE BATALLA", "TORRE", "lleva 3, todos a Lv.50", "record: %u victorias", "COMBATE %u", "%u victorias seguidas", "ahora: %s!", "fin: %u victorias", "nuevo record!", "EMPEZAR", "RETIRARSE",
    "un %s salvaje!", "Aparecio un %s salvaje!", "POKE BALL", "Lanzas una Poke Ball!", "Oh no! Se escapo!", "Argh! Casi lo tenias!", "Atrapado! Ya tienes a %s!", "se une a tu equipo", "va a tu caja", "no hay sitio en la caja", "el %s salvaje se debilito", "SALVAJES", "CRIAR", "ahora no se puede", "cuida antes a tu Pokemon", "%s: %s!", "sin efecto en combate", "%s se escondio bajo tierra!", "%s volo muy alto!", "%s esquivo el ataque!", "Huir del combate?", "Elige quien sale", "Empezo a llover!", "El sol pega fuerte!", "Se levanto una tormenta de arena!", "Empezo a granizar!", "Dejo de llover.", "El sol se debilito.", "La tormenta de arena amaino.", "Dejo de granizar.", "%s sufre la arena!", "%s sufre el granizo!", "Pero fallo!", "LLUVIA", "SOL", "ARENA", "GRANIZO", },
  // ---------------- EN ----------------
  {
    "Evolving!", "Yum yum!", "It likes it!", "It's hungry!", "Needs a bath!",
    "Worn out...", "Feeling sad...", "A bit chubby...", "It's SHINY!!", "It's happy",
    "THANKS! Farewell", "It ran away...", "Bye! Waving goodbye...",
    "EGG", "Legendary egg!?", "Rare egg!", "Tap the egg...", "It moves!", "Almost there!",
    "POKEDEX %u/%u",
    "%s%s Lv.%u",
    "Release %s?", "YES", "NO",
    "%u HITS", "STR +%u", "NEW RECORD!", "BEST: %u", "HIT FAST!",
    "SCORE: %u", "So much fun!", "+happiness",
    "SET TIME", "HOUR", "MIN", "swipe up: cancel", "Lang",
    "MEDAL!", "AWESOME!", "%u DAY STREAK!",
    "STREAK %u  best %u", "BOND", "BERRY ???", "RED BERRY", "BLUE BERRY", "GREEN BERRY",
    "%s   AGE %lud", "tap name: rename",
    "BATTLE", "ATK", "DEF", "SPD", "WGT", "TRAIN STRENGTH",
    "MEDALS %d/%d", "tap: back",
    "NAME:", "tap to go back",
    "FOOD", "JOY", "ENE", "HYG",
    "BEST %u",
    "PROGRESS", "Lv.%u", "%u min to Lv.%u", "EVOLUTION", "Final form",
    "Ready to evolve!", "All needs >=40 to evolve",
    "Evolves in %u lv.", "Slip-ups: %u",
    "SND ON", "SND OFF",
    "EVOLVE!", "%s wants to tell you...", "%s feels abandoned...",
    "Evolve?", "Keep form", "Say goodbye?", "Goodbye", "Stay together",
    "Choose your starter",
    "No sprites", "Load them onto the SD",
    "HP", "IV %u",
    "MENU", "SETTINGS", "CLOSE", "PARTY %u/6", "- empty -", "%s joined the party!", "Party full: pick who to replace", "Let it go",
    "STATS", "TRAINING", "STRENGTH", "SPEED", "DEFENCE", "Grows on its own when happy",
    "MOVES", "- empty -", "Choose a move", "Tap a slot to change", "PWR %u", "STATUS",
    "%s wants to learn", "Do not learn",
    "%s used %s", "Super effective!", "Not very effective...", "It had no effect...",
    "%s missed!", "Critical hit!", "%s fainted!", "It hurt itself!",
    "%s: %s", "PARALYSED", "BURNED", "POISONED", "ASLEEP", "FROZEN", "CONFUSED",
    "You win!", "You lost...",
    "%s sends out %s", "Go, %s!", "GYMS", "BADGES %u/8", "TRAINER",
 "SPEED +%u", "tap: change avatar", "%u earned in all", "EASY", "HARD", "CHOSEN %u/%u", "FIGHT", "LOCKED", "POKEMON", "%s defeated!", "NEW BADGE!", "VOL %u", "BOX %u/%u", "swap with %s: pick a slot", "BOX", "BRING BACK", "only while an egg waits", "LAN BATTLE", "HOST", "JOIN", "searching...", "ready!", "different version", "host or join", "rival: %u mons", "the rival left", "waiting for the rival...", "AGAIN", "RUN", "where this egg comes from", "%s +%u", "trained as far as it can go", "CHOOSE A REGION", "RETIRE", "Retire it early?", "the next one evolves a day later", "evolves a day later",
   "NEEDS PACK", "RELEASE", "gone for good", "TO PARTY", "it will not join your party",
    "TRADE", "YOU", "tap to choose", "waiting for %s", "%s says yes!", "TAKE BACK", "saving, keep it on", "%s is yours now!", "trade cancelled",
    "both open this screen", "one of you chose battle", "unfinished with %s", "FINISH IT", "GIVE UP", "SURE?", "theirs could be lost", "party and box are empty", "make room in your box",
    "BATTLE TOWER", "TOWER", "bring 3, all at Lv.50", "best: %u wins", "BATTLE %u", "%u wins in a row", "next up: %s!", "run over: %u wins", "new record!", "START", "QUIT",
    "a wild %s!", "A wild %s appeared!", "POKE BALL", "You threw a Poke Ball!", "Oh no! It broke free!", "Argh! Almost had it!", "Gotcha! %s was caught!", "it joined your party", "it went to your box", "no room in your box", "the wild %s fainted", "WILD", "RAISE", "not right now", "look after yours first","%s's %s!", "no effect in battle", "%s burrowed underground!", "%s flew up high!", "%s avoided the attack!", "Run from the battle?", "Choose who goes next", "It started to rain!", "The sunlight turned harsh!", "A sandstorm kicked up!", "It started to hail!", "The rain stopped.", "The sunlight faded.", "The sandstorm subsided.", "The hail stopped.", "%s is buffeted by sand!", "%s is pelted by hail!", "But it failed!", "RAIN", "SUN", "SAND", "HAIL", },
  // ---------------- FR ----------------
  {
    "Il evolue!", "Miam miam!", "Il aime ca!", "Il a faim!", "Besoin d'un bain!",
    "Epuise...", "Triste...", "Un peu rond...", "C'est SHINY!!", "Il est content",
    "MERCI! Adieu", "Il s'est enfui...", "Au revoir!",
    "OEUF", "Oeuf legendaire!?", "Oeuf rare!", "Touche l'oeuf...", "Il bouge!", "Presque la!",
    "POKEDEX %u/%u",
    "%s%s Niv.%u",
    "Relacher %s?", "OUI", "NON",
    "%u COUPS", "FORCE +%u", "NOUVEAU RECORD!", "RECORD: %u", "FRAPPE VITE!",
    "SCORE: %u", "Trop bien!", "+bonheur",
    "REGLER L'HEURE", "HEURE", "MIN", "glisse haut: annuler", "Langue",
    "MEDAILLE!", "SUPER!", "SERIE %u JOURS!",
    "SERIE %u  rec %u", "LIEN", "BAIE ???", "BAIE ROUGE", "BAIE BLEUE", "BAIE VERTE",
    "%s   AGE %lud", "touche le nom: renommer",
    "COMBAT", "ATQ", "DEF", "VIT", "PDS", "ENTRAINER FORCE",
    "MEDAILLES %d/%d", "touche: retour",
    "NOM:", "touche pour revenir",
    "NOUR", "JOIE", "ENE", "HYG",
    "REC %u",
    "PROGRES", "Niv.%u", "%u min pour Niv.%u", "EVOLUTION", "Forme finale",
    "Pret a evoluer!", "Tout a 40 pour evoluer",
    "Evolue dans %u niv.", "Negligences: %u",
    "SON ON", "SON OFF",
    "EVOLUER", "%s veut te parler...", "%s se sent abandonne...",
    "Evoluer?", "Garder forme", "Dire adieu?", "Adieu", "Rester ensemble",
    "Choisis ton starter",
    "Pas de sprites", "Charge-les sur la SD",
    "PV", "IV %u",
    "MENU", "REGLAGES", "FERMER", "EQUIPE %u/6", "- vide -", "%s rejoint l'equipe!", "Equipe pleine: qui remplacer?", "Le laisser partir",
    "STATS", "ENTRAINEMENT", "FORCE", "VITESSE", "DEFENSE", "Monte seule s'il est heureux",
    "CAPACITES", "- vide -", "Choisis une capacite", "Touche pour changer", "PUI %u", "STATUT",
    "%s veut apprendre", "Ne pas apprendre",
    "%s utilise %s", "Tres efficace!", "Peu efficace...", "Aucun effet...",
    "%s a rate!", "Coup critique!", "%s est K.O.!", "Il se blesse!",
    "%s: %s", "PARALYSIE", "BRULURE", "POISON", "ENDORMI", "GELE", "CONFUSION",
    "Gagne!", "Perdu...",
    "%s envoie %s", "Vas-y, %s!", "ARENES", "BADGES %u/8", "DRESSEUR", "VITESSE +%u", "touche: changer d'avatar", "%u au total", "NORMAL", "DIFFICILE", "CHOISIS %u/%u", "COMBATTRE", "VERROUILLE", "POKEMON", "%s vaincu!", "NOUVEAU BADGE!", "VOL %u", "BOITE %u/%u", "echanger avec %s: choisis", "BOITE", "RAMENER", "seulement avec un oeuf", "COMBAT LAN", "CREER", "REJOINDRE", "recherche...", "pret!", "version differente", "creer ou rejoindre", "rival: %u mons", "le rival est parti", "en attente du rival...", "ENCORE", "FUIR", "d ou vient cet oeuf", "%s +%u", "ne peut plus progresser", "CHOISIS TA REGION", "RETIRER", "Retirer maintenant?", "le suivant evolue un jour plus tard", "evolue un jour plus tard",
   "PACK REQUIS", "RELACHER", "parti pour de bon", "A L EQUIPE", "ne rejoindra pas l equipe",
    "ECHANGE", "TOI", "touche pour choisir", "en attente de %s", "%s dit oui!", "ANNULER", "sauvegarde, n'eteins pas", "%s est a toi!", "echange annule",
    "ouvrez tous deux cet ecran", "l'un a choisi combat", "inacheve avec %s", "TERMINER", "ABANDONNER", "SUR?", "le sien peut se perdre", "equipe et boite vides", "fais de la place en boite",
    "TOUR DE COMBAT", "TOUR", "3 Pokemon, tous Lv.50", "record: %u victoires", "COMBAT %u", "%u victoires de suite", "prochain: %s!", "fin: %u victoires", "nouveau record!", "COMMENCER", "ABANDONNER",
    "un %s sauvage!", "Un %s sauvage apparait!", "POKE BALL", "Tu lances une Poke Ball!", "Oh non! Il s'est libere!", "Argh! Presque!", "Gotcha! %s est attrape!", "il rejoint ton equipe", "il va dans ta boite", "plus de place en boite", "le %s sauvage est K.O.", "SAUVAGES", "ELEVER", "pas maintenant", "occupe-toi du tien d'abord","%s : %s !", "sans effet en combat", "%s s'enfonce sous terre !", "%s s'envole !", "%s evite l'attaque !", "Fuir le combat ?", "Qui envoyer ?", "Il commence a pleuvoir !", "Le soleil brille fort !", "Une tempete de sable se leve !", "Il commence a greler !", "La pluie s'arrete.", "Le soleil s'affaiblit.", "La tempete de sable se calme.", "La grele s'arrete.", "%s subit le sable !", "%s subit la grele !", "Mais cela echoue !", "PLUIE", "SOLEIL", "SABLE", "GRELE", },
  // ---------------- DE ----------------
  {
    "Entwickelt sich!", "Mampf mampf!", "Gefaellt ihm!", "Hat Hunger!", "Braucht ein Bad!",
    "Erschoepft...", "Traurig...", "Etwas rundlich...", "Es ist SHINY!!", "Es ist froh",
    "DANKE! Lebwohl", "Es ist weg...", "Tschuess! Winkt",
    "EI", "Legendaeres Ei!?", "Seltenes Ei!", "Beruehre das Ei...", "Es bewegt sich!", "Fast soweit!",
    "POKEDEX %u/%u",
    "%s%s Lv.%u",
    "%s freilassen?", "JA", "NEIN",
    "%u TREFFER", "KRAFT +%u", "NEUER REKORD!", "REKORD: %u", "SCHNELL HAUEN!",
    "PUNKTE: %u", "Wie schoen!", "+Freude",
    "ZEIT STELLEN", "STD", "MIN", "hoch wischen: abbruch", "Sprache",
    "MEDAILLE!", "TOLL!", "%u TAGE SERIE!",
    "SERIE %u  rek %u", "BND", "BEERE ???", "ROTE BEERE", "BLAUE BEERE", "GRUENE BEERE",
    "%s   ALTER %lud", "Name tippen: umbenennen",
    "KAMPF", "ANG", "VER", "INI", "GEW", "KRAFT TRAINIEREN",
    "MEDAILLEN %d/%d", "tippen: zurueck",
    "NAME:", "tippen zum zurueck",
    "ESS", "FRO", "ENE", "HYG",
    "REK %u",
    "FORTSCHRITT", "Lv.%u", "%u min bis Lv.%u", "ENTWICKLUNG", "Endform",
    "Bereit zur Entwicklung!", "Alles >=40 zur Entwicklung",
    "Entwickelt in %u Lv.", "Patzer: %u",
    "TON AN", "TON AUS",
    "ENTWICKELN", "%s will dir etwas sagen...", "%s fuehlt sich verlassen...",
    "Entwickeln?", "Form behalten", "Abschied?", "Lebwohl", "Zusammen bleiben",
    "Waehle dein Starter",
    "Keine Sprites", "Auf die SD laden",
    "KP", "IV %u",
    "MENU", "EINSTELLUNGEN", "SCHLIESSEN", "TEAM %u/6", "- leer -", "%s kommt ins Team!", "Team voll: wen ersetzen?", "Ziehen lassen",
    "WERTE", "TRAINING", "STAERKE", "TEMPO", "ABWEHR", "Steigt von selbst bei guter Laune",
    "ATTACKEN", "- leer -", "Attacke waehlen", "Tippen zum Aendern", "STK %u", "STATUS",
    "%s will lernen", "Nicht lernen",
    "%s setzt %s ein", "Sehr effektiv!", "Nicht sehr effektiv...", "Keine Wirkung...",
    "%s hat verfehlt!", "Volltreffer!", "%s wurde besiegt!", "Es verletzt sich!",
    "%s: %s", "PARALYSE", "VERBRANNT", "VERGIFTET", "SCHLAEFT", "GEFROREN", "VERWIRRT",
    "Gewonnen!", "Verloren...",
    "%s schickt %s", "Los, %s!", "ARENEN", "ORDEN %u/8", "TRAINER", "TEMPO +%u", "tippen: Avatar wechseln", "%u insgesamt", "NORMAL", "SCHWER", "GEWAEHLT %u/%u", "KAEMPFEN", "GESPERRT", "POKEMON", "%s besiegt!", "NEUER ORDEN!", "LAUT %u", "BOX %u/%u", "mit %s tauschen: waehle", "BOX", "ZURUECK", "nur mit einem Ei", "LAN KAMPF", "HOSTEN", "BEITRETEN", "suche...", "bereit!", "andere Version", "hosten oder beitreten", "Gegner: %u", "der Gegner ist weg", "warte auf den Gegner...", "NOCHMAL", "FLUCHT", "woher dieses Ei kommt", "%s +%u", "kann nicht weiter trainieren", "WAEHLE DEINE REGION", "VERABSCHIEDEN", "Jetzt verabschieden?", "das naechste entwickelt sich einen Tag spaeter", "entwickelt sich einen Tag spaeter",
   "PACK FEHLT", "FREILASSEN", "fuer immer weg", "INS TEAM", "kommt nicht ins team",
    "TAUSCH", "DU", "tippen zum waehlen", "warte auf %s", "%s sagt ja!", "ZURUECK", "speichert, anlassen", "%s gehoert jetzt dir!", "Tausch abgebrochen",
    "beide diesen Schirm oeffnen", "einer waehlte Kampf", "unfertig mit %s", "BEENDEN", "AUFGEBEN", "SICHER?", "ihres kann verloren gehen", "Team und Box sind leer", "mach Platz in der Box",
    "DUELLTURM", "TURM", "3 mitnehmen, alle Lv.50", "Rekord: %u Siege", "KAMPF %u", "%u Siege in Folge", "jetzt: %s!", "Ende: %u Siege", "neuer Rekord!", "STARTEN", "AUFHOEREN",
    "ein wildes %s!", "Ein wildes %s erscheint!", "POKE BALL", "Du wirfst einen Pokeball!", "Oh nein! Es ist frei!", "Argh! Fast!", "Geschafft! %s gefangen!", "es kommt in dein Team", "es kommt in die Box", "kein Platz in der Box", "das wilde %s ist besiegt", "WILDE", "AUFZIEHEN", "gerade nicht", "kuemmere dich erst um deins","%s: %s!", "im Kampf ohne Wirkung", "%s grabt sich ein!", "%s fliegt hoch hinauf!", "%s weicht aus!", "Aus dem Kampf fliehen?", "Wer kommt als Naechstes?", "Es beginnt zu regnen!", "Das Sonnenlicht ist stark!", "Ein Sandsturm kommt auf!", "Es beginnt zu hageln!", "Der Regen hoert auf.", "Das Sonnenlicht laesst nach.", "Der Sandsturm legt sich.", "Der Hagel hoert auf.", "%s leidet unter Sand!", "%s leidet unter Hagel!", "Es schlaegt fehl!", "REGEN", "SONNE", "SAND", "HAGEL", },
  // ---------------- IT ----------------
  {
    "Si evolve!", "Gnam gnam!", "Gli piace!", "Ha fame!", "Vuole un bagno!",
    "Esausto...", "Triste...", "Un po' cicciotto...", "E' SHINY!!", "E' felice",
    "GRAZIE! Addio", "E' scappato...", "Ciao! Saluta",
    "UOVO", "Uovo leggendario!?", "Uovo raro!", "Tocca l'uovo...", "Si muove!", "Ci siamo quasi!",
    "POKEDEX %u/%u",
    "%s%s Lv.%u",
    "Liberare %s?", "SI", "NO",
    "%u COLPI", "FORZA +%u", "NUOVO RECORD!", "RECORD: %u", "COLPISCI VELOCE!",
    "PUNTI: %u", "Che gioia!", "+felicita",
    "IMPOSTA ORA", "ORA", "MIN", "scorri su: annulla", "Lingua",
    "MEDAGLIA!", "GRANDE!", "SERIE %u GIORNI!",
    "SERIE %u  rec %u", "LEG", "BACCA ???", "BACCA ROSSA", "BACCA BLU", "BACCA VERDE",
    "%s   ETA %lud", "tocca il nome: rinomina",
    "LOTTA", "ATT", "DIF", "VEL", "PES", "ALLENA FORZA",
    "MEDAGLIE %d/%d", "tocca: indietro",
    "NOME:", "tocca per tornare",
    "CIB", "GIO", "ENE", "IGI",
    "REC %u",
    "PROGRESSI", "Lv.%u", "%u min per Lv.%u", "EVOLUZIONE", "Forma finale",
    "Pronto a evolvere!", "Tutto a 40 per evolvere",
    "Evolve tra %u liv.", "Disattenzioni: %u",
    "AUD ON", "AUD OFF",
    "EVOLVI", "%s vuole dirti qualcosa...", "%s si sente abbandonato...",
    "Evolvere?", "Mantieni forma", "Salutare?", "Addio", "Restare insieme",
    "Scegli l'iniziale",
    "Senza sprite", "Caricali sulla SD",
    "PS", "IV %u",
    "MENU", "IMPOSTAZIONI", "CHIUDI", "SQUADRA %u/6", "- vuoto -", "%s entra in squadra!", "Squadra piena: chi sostituire?", "Lasciarlo andare",
    "STATS", "ALLENAMENTO", "FORZA", "VELOCITA", "DIFESA", "Sale da sola se sta bene",
    "MOSSE", "- vuoto -", "Scegli una mossa", "Tocca per cambiare", "POT %u", "STATO",
    "%s vuole imparare", "Non imparare",
    "%s usa %s", "Superefficace!", "Non molto efficace...", "Nessun effetto...",
    "%s ha mancato!", "Brutto colpo!", "%s e\' esausto!", "Si e ferito!",
    "%s: %s", "PARALISI", "SCOTTATURA", "VELENO", "ADDORMENTATO", "CONGELATO", "CONFUSIONE",
    "Hai vinto!", "Hai perso...",
    "%s manda %s", "Vai, %s!", "PALESTRE", "MEDAGLIE %u/8", "ALLENATORE", "VELOCITA +%u", "tocca: cambia avatar", "%u in totale", "NORMALE", "DIFFICILE", "SCELTI %u/%u", "LOTTA", "BLOCCATO", "POKEMON", "%s sconfitto!", "NUOVA MEDAGLIA!", "VOL %u", "BOX %u/%u", "scambia con %s: scegli", "BOX", "RIPORTA", "solo con un uovo", "LOTTA LAN", "CREA", "ENTRA", "ricerca...", "pronto!", "versione diversa", "crea o entra", "rivale: %u mons", "il rivale se n' e andato", "in attesa del rivale...", "ANCORA", "FUGGI", "da quale regione viene l uovo", "%s +%u", "non puo allenarsi oltre", "SCEGLI LA REGIONE", "RITIRARE", "Ritirarla adesso?", "il prossimo evolve un giorno dopo", "evolve un giorno dopo",
   "MANCA PACK", "LIBERA", "via per sempre", "AL GRUPPO", "non entrera nel gruppo",
    "SCAMBIO", "TU", "tocca per scegliere", "in attesa di %s", "%s dice di si!", "ANNULLA", "salvataggio, non spegnere", "%s e' tuo!", "scambio annullato",
    "aprite entrambi lo schermo", "uno ha scelto lotta", "in sospeso con %s", "COMPLETA", "RINUNCIA", "SICURO?", "il suo potrebbe perdersi", "squadra e box vuoti", "fai spazio nel box",
    "TORRE LOTTA", "TORRE", "porta 3, tutti Lv.50", "record: %u vittorie", "LOTTA %u", "%u vittorie di fila", "ora: %s!", "fine: %u vittorie", "nuovo record!", "INIZIA", "RITIRATI",
    "un %s selvatico!", "Appare un %s selvatico!", "POKE BALL", "Lanci una Poke Ball!", "Oh no! Si e liberato!", "Argh! Quasi!", "Preso! %s e' tuo!", "entra nella squadra", "va nel box", "box pieno", "il %s selvatico e' KO", "SELVATICI", "ALLEVA", "non ora", "prima cura il tuo","%s: %s!", "nessun effetto in lotta", "%s si nasconde sottoterra!", "%s vola in alto!", "%s evita l'attacco!", "Fuggire dalla lotta?", "Chi mandi in campo?", "Ha iniziato a piovere!", "La luce del sole e forte!", "Si alza una tempesta di sabbia!", "Ha iniziato a grandinare!", "Ha smesso di piovere.", "La luce del sole si attenua.", "La tempesta di sabbia si placa.", "Ha smesso di grandinare.", "%s subisce la sabbia!", "%s subisce la grandine!", "Ma fallisce!", "PIOGGIA", "SOLE", "SABBIA", "GRANDINE", },
  // ---------------- PT ----------------
  {
    "Evoluindo!", "Nham nham!", "Ele gosta!", "Esta com fome!", "Precisa de banho!",
    "Exausto...", "Triste...", "Um pouco gordinho...", "E SHINY!!", "Esta feliz",
    "OBRIGADO! Adeus", "Fugiu...", "Tchau! Acena",
    "OVO", "Ovo lendario!?", "Ovo raro!", "Toque no ovo...", "Mexe-se!", "Quase la!",
    "POKEDEX %u/%u",
    "%s%s Niv.%u",
    "Soltar %s?", "SIM", "NAO",
    "%u GOLPES", "FORCA +%u", "NOVO RECORDE!", "RECORDE: %u", "BATA RAPIDO!",
    "PONTOS: %u", "Que alegria!", "+alegria",
    "AJUSTAR HORA", "HORA", "MIN", "deslize cima: cancelar", "Idioma",
    "MEDALHA!", "OTIMO!", "%u DIAS SEGUIDOS!",
    "SEQ %u  rec %u", "LACO", "BAGA ???", "BAGA VERMELHA", "BAGA AZUL", "BAGA VERDE",
    "%s   IDADE %lud", "toque no nome: renomear",
    "COMBATE", "ATQ", "DEF", "VEL", "PES", "TREINAR FORCA",
    "MEDALHAS %d/%d", "toque: voltar",
    "NOME:", "toque para voltar",
    "COM", "ALE", "ENE", "HIG",
    "REC %u",
    "PROGRESSO", "Niv.%u", "%u min para Niv.%u", "EVOLUCAO", "Forma final",
    "Pronto a evoluir!", "Tudo a 40 para evoluir",
    "Evolui em %u niv.", "Descuidos: %u",
    "SOM ON", "SOM OFF",
    "EVOLUIR", "%s quer dizer-te algo...", "%s sente-se abandonado...",
    "Evoluir?", "Manter forma", "Despedir?", "Adeus", "Ficar juntos",
    "Escolhe o inicial",
    "Sem sprites", "Carrega-os no SD",
    "PS", "IV %u",
    "MENU", "AJUSTES", "FECHAR", "EQUIPA %u/6", "- vazio -", "%s junta-se a equipa!", "Equipa cheia: quem substituir?", "Deixa-lo ir",
    "STATS", "TREINO", "FORCA", "VELOCIDADE", "DEFESA", "Sobe sozinha se estiver bem",
    "GOLPES", "- vazio -", "Escolhe um golpe", "Toca para mudar", "POT %u", "ESTADO",
    "%s quer aprender", "Nao aprender",
    "%s usa %s", "Super eficaz!", "Pouco eficaz...", "Nao teve efeito...",
    "%s falhou!", "Acerto critico!", "%s desmaiou!", "Feriu-se!",
    "%s: %s", "PARALISIA", "QUEIMADURA", "VENENO", "A DORMIR", "CONGELADO", "CONFUSAO",
    "Ganhaste!", "Perdeste...",
    "%s envia %s", "Vai, %s!", "GINASIOS", "MEDALHAS %u/8", "TREINADOR", "VELOCIDADE +%u", "toca: mudar avatar", "%u no total", "NORMAL", "DIFICIL", "ESCOLHIDOS %u/%u", "LUTAR", "BLOQUEADO", "POKEMON", "%s derrotado!", "NOVA MEDALHA!", "VOL %u", "CAIXA %u/%u", "trocar com %s: escolhe", "CAIXA", "TRAZER", "so com um ovo", "COMBATE LAN", "CRIAR", "ENTRAR", "a procurar...", "pronto!", "versao diferente", "criar ou entrar", "rival: %u mons", "o rival saiu", "a esperar pelo rival...", "OUTRA VEZ", "FUGIR", "de que regiao vem o ovo", "%s +%u", "ja nao pode treinar mais", "ESCOLHE A REGIAO", "REFORMAR", "Reformar agora?", "o proximo evolui um dia depois", "evolui um dia depois",
   "FALTA PACK", "SOLTAR", "vai para sempre", "A EQUIPA", "nao entrara na equipa",
    "TROCA", "TU", "toca para escolher", "a espera de %s", "%s diz que sim!", "DESFAZER", "a guardar, nao desligues", "%s e teu!", "troca cancelada",
    "abram os dois este ecra", "um escolheu combate", "por acabar com %s", "TERMINAR", "DESISTIR", "CERTEZA?", "o deles pode perder-se", "equipa e caixa vazias", "arranja espaco na caixa",
    "TORRE BATALHA", "TORRE", "leva 3, todos Lv.50", "recorde: %u vitorias", "BATALHA %u", "%u vitorias seguidas", "agora: %s!", "fim: %u vitorias", "novo recorde!", "COMECAR", "DESISTIR",
    "um %s selvagem!", "Apareceu um %s selvagem!", "POKE BALL", "Lancaste uma Poke Ball!", "Oh nao! Escapou!", "Argh! Quase!", "Apanhado! %s e teu!", "junta-se a equipa", "vai para a caixa", "sem espaco na caixa", "o %s selvagem desmaiou", "SELVAGENS", "CRIAR", "agora nao", "cuida primeiro do teu","%s: %s!", "sem efeito em batalha", "%s cavou para debaixo da terra!", "%s voou bem alto!", "%s evitou o ataque!", "Fugir da batalha?", "Quem vai a seguir?", "Comecou a chover!", "O sol esta forte!", "Comecou uma tempestade de areia!", "Comecou a cair granizo!", "A chuva parou.", "O sol enfraqueceu.", "A tempestade de areia acalmou.", "O granizo parou.", "%s sofre com a areia!", "%s sofre com o granizo!", "Mas falhou!", "CHUVA", "SOL", "AREIA", "GRANIZO", },
};

// Nombres de medalla en sus tres longitudes [idioma][medalla].
static const char *const MED_NAME[LANG_COUNT][MED_COUNT] = {
  { "Nv.10", "Nv.25", "Nv.50", "BAYA", "RACHA 7", "VINCULO", "FORMA TOPE", "EN FORMA" },
  { "Lv.10", "Lv.25", "Lv.50", "BERRY", "7 STREAK", "BOND", "TOP FORM", "IN SHAPE" },
  { "Niv.10", "Niv.25", "Niv.50", "BAIE", "SERIE 7", "LIEN", "FORME MAX", "EN FORME" },
  { "Lv.10", "Lv.25", "Lv.50", "BEERE", "7 SERIE", "BINDUNG", "ENDFORM", "FIT" },
  { "Lv.10", "Lv.25", "Lv.50", "BACCA", "SERIE 7", "LEGAME", "FORMA MAX", "IN FORMA" },
  { "Niv.10", "Niv.25", "Niv.50", "BAGA", "SEQ 7", "LACO", "FORMA MAX", "EM FORMA" },
};
static const char *const MED_LBL[LANG_COUNT][MED_COUNT] = {
  { "Nv10", "Nv25", "Nv50", "BAYA", "7DIAS", "VINC", "TOPE", "SANO" },
  { "Lv10", "Lv25", "Lv50", "BERRY", "7DAYS", "BOND", "TOP", "FIT" },
  { "Niv10", "Niv25", "Niv50", "BAIE", "7JRS", "LIEN", "MAX", "FORME" },
  { "Lv10", "Lv25", "Lv50", "BEERE", "7TAGE", "BND", "END", "FIT" },
  { "Lv10", "Lv25", "Lv50", "BACCA", "7GG", "LEG", "MAX", "FIT" },
  { "Niv10", "Niv25", "Niv50", "BAGA", "7DIAS", "LACO", "MAX", "FIT" },
};
static const char *const MED_DSC[LANG_COUNT][MED_COUNT] = {
  { "NIVEL 10", "NIVEL 25", "NIVEL 50", "BAYA HALLADA",
    "RACHA 7 DIAS", "VINCULO MAX", "FORMA FINAL", "EN FORMA" },
  { "LEVEL 10", "LEVEL 25", "LEVEL 50", "BERRY FOUND",
    "7 DAY STREAK", "MAX BOND", "FINAL FORM", "IN SHAPE" },
  { "NIVEAU 10", "NIVEAU 25", "NIVEAU 50", "BAIE TROUVEE",
    "SERIE 7 JOURS", "LIEN MAX", "FORME FINALE", "EN FORME" },
  { "LEVEL 10", "LEVEL 25", "LEVEL 50", "BEERE GEFUNDEN",
    "7 TAGE SERIE", "MAX BINDUNG", "ENDFORM", "FIT" },
  { "LIVELLO 10", "LIVELLO 25", "LIVELLO 50", "BACCA TROVATA",
    "SERIE 7 GIORNI", "LEGAME MAX", "FORMA FINALE", "IN FORMA" },
  { "NIVEL 10", "NIVEL 25", "NIVEL 50", "BAGA ACHADA",
    "SEQ 7 DIAS", "LACO MAX", "FORMA FINAL", "EM FORMA" },
};

// Natures [language][nature], in the games' order (see nature.h). ES, FR, DE and
// IT are the official names with the accents removed (KUEHN, MAESSIG). There is
// no official Portuguese translation of natures, so PT is our own.
static const char *const NAT_NAME[LANG_COUNT][NATURE_COUNT] = {
  { "FUERTE", "HURANA", "AUDAZ", "FIRME", "PICARA", "OSADA", "DOCIL", "PLACIDA", "AGITADA", "FLOJA", "MIEDOSA", "ACTIVA", "SERIA", "ALEGRE", "INGENUA", "MODESTA", "AFABLE", "MANSA", "TIMIDA", "ALOCADA", "SERENA", "AMABLE", "GROSERA", "CAUTA", "RARA" },
  { "HARDY", "LONELY", "BRAVE", "ADAMANT", "NAUGHTY", "BOLD", "DOCILE", "RELAXED", "IMPISH", "LAX", "TIMID", "HASTY", "SERIOUS", "JOLLY", "NAIVE", "MODEST", "MILD", "QUIET", "BASHFUL", "RASH", "CALM", "GENTLE", "SASSY", "CAREFUL", "QUIRKY" },
  { "HARDI", "SOLO", "BRAVE", "RIGIDE", "MAUVAIS", "ASSURE", "DOCILE", "RELAX", "MALIN", "LACHE", "TIMIDE", "PRESSE", "SERIEUX", "JOVIAL", "NAIF", "MODESTE", "DOUX", "DISCRET", "PUDIQUE", "FOUFOU", "CALME", "GENTIL", "MALPOLI", "PRUDENT", "BIZARRE" },
  { "ROBUST", "SOLO", "MUTIG", "HART", "FRECH", "KUEHN", "SANFT", "LOCKER", "PFIFFIG", "LASCH", "SCHEU", "HASTIG", "ERNST", "FROH", "NAIV", "MAESSIG", "MILD", "RUHIG", "ZAGHAFT", "HITZIG", "STILL", "ZART", "FORSCH", "SACHT", "KAUZIG" },
  { "ARDITA", "SCHIVA", "AUDACE", "DECISA", "BIRBONA", "SICURA", "DOCILE", "PLACIDA", "SCALTRA", "FIACCA", "TIMIDA", "LESTA", "SERIA", "ALLEGRA", "INGENUA", "MODESTA", "MITE", "QUIETA", "RITROSA", "ARDENTE", "CALMA", "GENTILE", "VIVACE", "CAUTA", "FURBA" },
  { "ROBUSTO", "SOLITARIO", "CORAJOSO", "FIRME", "TRAVESSO", "OUSADO", "DOCIL", "RELAXADO", "MALANDRO", "DESLEIXADO", "TIMIDO", "APRESSADO", "SERIO", "ALEGRE", "INGENUO", "MODESTO", "SUAVE", "CALADO", "ACANHADO", "IMPRUDENTE", "CALMO", "GENTIL", "ATREVIDO", "CUIDADOSO", "PECULIAR" },
};
// The five stats a nature can touch, short: ATK DEF SPEED SP.ATK SP.DEF.
static const char *const NAT_STAT[LANG_COUNT][NS_COUNT] = {
  { "ATQ", "DEF", "VEL", "AT.E", "DF.E" },
  { "ATK", "DEF", "SPD", "SP.A", "SP.D" },
  { "ATQ", "DEF", "VIT", "A.SP", "D.SP" },
  { "ANG", "VER", "INI", "SP.A", "SP.V" },
  { "ATT", "DIF", "VEL", "A.SP", "D.SP" },
  { "ATQ", "DEF", "VEL", "AT.E", "DF.E" },
};

const char *T(StrId id) { return STRINGS[gLang][id]; }
const char *medalName(int i)  { return MED_NAME[gLang][i]; }
const char *medalLabel(int i) { return MED_LBL[gLang][i]; }
const char *medalDesc(int i)  { return MED_DSC[gLang][i]; }
const char *abilityName(uint8_t a) {
  return ABILITY_NAMES[gLang][a < ABILITY_COUNT ? a : 0];
}
const char *natureName(uint8_t n) { return NAT_NAME[gLang][n % NATURE_COUNT]; }
const char *natureStatName(int s) {
  return (s >= 0 && s < NS_COUNT) ? NAT_STAT[gLang][s] : "";
}
// "ADAMANT +ATK -SP.A", or just the name for a neutral one.
void natureLine(char *buf, size_t n, uint8_t nat) {
  if (natureNeutral(nat)) snprintf(buf, n, "%s", natureName(nat));
  else snprintf(buf, n, "%s +%s -%s", natureName(nat),
                natureStatName(natureUp(nat)), natureStatName(natureDown(nat)));
}

void loadLang() {
  Preferences p;
  p.begin("tamapoke", true);  // solo lectura
  uint8_t v = p.getUChar("lang", LANG_DEFAULT);
  p.end();
  gLang = (v < LANG_COUNT) ? (Lang)v : LANG_DEFAULT;
}

void setLang(Lang l) {
  if (l >= LANG_COUNT) return;
  gLang = l;
  Preferences p;
  p.begin("tamapoke", false);
  p.putUChar("lang", (uint8_t)l);
  p.end();
}
