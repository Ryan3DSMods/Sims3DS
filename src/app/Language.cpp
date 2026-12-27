/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims app — see Language.h
#include "app/Language.h"
#include "app/Font.h"
#include "files/formats/iff/chunks/STR.h"
#include <cstring>

namespace simapp { namespace Language {

using FSO::Files::Formats::IFF::Chunks::STR;
using FSO::Files::Formats::IFF::Chunks::STRLangCode;

const std::vector<Info>& All() {
    static const std::vector<Info> list = {
        { 0, "Automatic" }, { 1, "English" }, { 3, "Fran\xE7" "ais" }, { 4, "Deutsch" }, { 5, "Italiano" }, { 6, "Espa\xF1ol" },
        { 7, "Nederlands" }, { 14, "Portugu\xEAs" }, { 8, "Dansk" }, { 9, "Svenska" }, { 10, "Norsk" }, { 11, "Suomi" } };
    return list;
}

int Resolve(int setting, int system) {
    for (auto& l : All()) if (l.Code != 0 && l.Code == setting) return setting;
    // CFG_Language: JP EN FR DE IT ES ZH KO NL PT RU TW (what the fonts cannot draw is English)
    static const int map[12] = { 1, 1, 3, 4, 5, 6, 1, 1, 7, 14, 1, 1 };
    return system >= 0 && system < 12 ? map[system] : 1;
}

void Apply(int code) { STR::DefaultLangCode = (STRLangCode)code; }
int Current() { return (int)STR::DefaultLangCode; }

// English, French, German, Italian, Spanish, Dutch, Danish, Swedish, Norwegian, Finnish, Portuguese (UTF-8)
static const char* const kText[][11] = {
    { "Memory is almost full", "La mémoire est presque pleine", "Der Speicher ist fast voll", "La memoria è quasi piena", "La memoria está casi llena", "Het geheugen is bijna vol", "Hukommelsen er næsten fuld", "Minnet är nästan fullt", "Minnet er nesten fullt", "Muisti on lähes täynnä", "A memória está quase cheia" },
    { "A lot is going on here. Save the game, go to the neighborhood and come back: that makes room again.", "Il se passe beaucoup de choses ici. Sauvegardez la partie, allez dans le quartier et revenez : cela libère de la place.", "Hier ist viel los. Speichere das Spiel, geh in die Nachbarschaft und komm zurück: Das schafft wieder Platz.", "Qui succedono molte cose. Salva il gioco, vai nel quartiere e torna: così si libera spazio.", "Aquí pasan muchas cosas. Guarda la partida, ve al vecindario y vuelve: así se libera espacio.", "Er gebeurt hier veel. Sla het spel op, ga naar de buurt en kom terug: dan is er weer ruimte.", "Der sker meget her. Gem spillet, gå til nabolaget og kom tilbage: Så er der plads igen.", "Det händer mycket här. Spara spelet, gå till grannskapet och kom tillbaka: då finns det plats igen.", "Det skjer mye her. Lagre spillet, gå til nabolaget og kom tilbake: Da blir det plass igjen.", "Täällä tapahtuu paljon. Tallenna peli, käy naapurustossa ja palaa takaisin: niin tilaa vapautuu.", "Está a acontecer muita coisa aqui. Guarda o jogo, vai ao bairro e volta: assim há espaço outra vez." },
    { "Choose your language", "Choisissez votre langue", "Wähle deine Sprache", "Scegli la lingua", "Elige tu idioma", "Kies je taal", "Vælg dit sprog", "Välj ditt språk", "Velg språk", "Valitse kieli", "Escolha o seu idioma" },
    { "You can change it later: Options, Play Options.", "Modifiable plus tard : Options, Options de jeu.", "Später änderbar: Optionen, Spieloptionen.", "Puoi cambiarla in seguito: Opzioni, Opzioni di gioco.", "Puedes cambiarlo luego: Opciones, Opciones de juego.", "Je kunt dit later wijzigen: Opties, Spelopties.", "Kan ændres senere: Indstillinger, Spil.", "Kan ändras senare: Alternativ, Spel.", "Kan endres senere: Alternativer, Spill.", "Voit vaihtaa myöhemmin: Asetukset, Peli.", "Pode mudar depois: Opções, Opções de jogo." },
    { "Place", "Placer", "Platzieren", "Posiziona", "Colocar", "Plaatsen", "Placer", "Placera", "Plasser", "Sijoita", "Colocar" },
    { "Buy", "Acheter", "Kaufen", "Compra", "Comprar", "Kopen", "Køb", "Köp", "Kjøp", "Osta", "Comprar" },
    { "Sell", "Vendre", "Verkaufen", "Vendi", "Vender", "Verkopen", "Sælg", "Sälj", "Selg", "Myy", "Vender" },
    { "Remove", "Retirer", "Entfernen", "Rimuovi", "Quitar", "Verwijder", "Fjern", "Ta bort", "Fjern", "Poista", "Remover" },
    { "Cancel", "Annuler", "Abbrechen", "Annulla", "Cancelar", "Annuleren", "Annuller", "Avbryt", "Avbryt", "Peruuta", "Cancelar" },
    { "Put back", "Remettre", "Zurück", "Rimetti", "Devolver", "Terugzet", "Sæt tilbage", "Ställ åter", "Sett tilbake", "Palauta", "Devolver" },
    { "Done", "Terminé", "Fertig", "Fatto", "Listo", "Klaar", "Færdig", "Klar", "Ferdig", "Valmis", "Pronto" },
    { "Free", "Gratuit", "Gratis", "Gratis", "Gratis", "Gratis", "Gratis", "Gratis", "Gratis", "Ilmainen", "Grátis" },
    { "Sells for ", "Prix de vente : ", "Verkaufswert: ", "Valore: ", "Se vende por ", "Verkoopprijs: ", "Salgspris: ", "Säljpris: ", "Salgspris: ", "Myyntihinta: ", "Vende por " },
    { "  -  tap again or A to buy", "  -  retouchez ou A pour acheter", "  -  nochmal tippen oder A: kaufen", "  -  ritocca o A per comprare", "  -  toca otra vez o A: comprar", "  -  tik nogmaals of A: kopen", "  -  tryk igen eller A: køb", "  -  tryck igen eller A: köp", "  -  trykk igjen eller A: kjøp", "  -  napauta uudelleen tai A: osta", "  -  toque de novo ou A: comprar" },
    { ": tap a tile, then Place", " : touchez une case, puis Placer", ": Feld antippen, dann Platzieren", ": tocca una casella, poi Posiziona", ": toca una casilla y Colocar", ": tik een vak aan, dan Plaatsen", ": tryk på et felt, så Placer", ": tryck på en ruta, sedan Placera", ": trykk på en rute, så Plasser", ": napauta ruutua, sitten Sijoita", ": toque num quadrado e Colocar" },
    { "Y / buttons: rotate   B: cancel   X: sell", "Y / boutons : tourner   B : annuler   X : vendre", "Y / Tasten: drehen   B: abbrechen   X: verkaufen", "Y / pulsanti: ruota   B: annulla   X: vendi", "Y / botones: girar   B: cancelar   X: vender", "Y / knoppen: draaien   B: annuleren   X: verkopen", "Y / knapper: drej   B: annuller   X: sælg", "Y / knappar: vrid   B: avbryt   X: sälj", "Y / knapper: roter   B: avbryt   X: selg", "Y / napit: käännä   B: peruuta   X: myy", "Y / botões: girar   B: cancelar   X: vender" },
    { "Tap an object to move or sell it.", "Touchez un objet pour le déplacer ou le vendre.", "Tippe ein Objekt an, um es zu bewegen oder zu verkaufen.", "Tocca un oggetto per spostarlo o venderlo.", "Toca un objeto para moverlo o venderlo.", "Tik een object aan om het te verplaatsen of te verkopen.", "Tryk på en ting for at flytte eller sælge den.", "Tryck på ett föremål för att flytta eller sälja det.", "Trykk på en ting for å flytte eller selge den.", "Napauta esinettä siirtääksesi tai myydäksesi sen.", "Toque num objeto para o mover ou vender." },
    { "Catalog", "Catalogue", "Katalog", "Catalogo", "Catálogo", "Catalogus", "Katalog", "Katalog", "Katalog", "Luettelo", "Catálogo" },
    { "Tools", "Outils", "Werkzeuge", "Strumenti", "Herramientas", "Gereedschap", "Værktøj", "Verktyg", "Verktøy", "Työkalut", "Ferramentas" },
    { "Pick a room", "Choisissez une pièce", "Wähle einen Raum", "Scegli una stanza", "Elige una habitación", "Kies een kamer", "Vælg et rum", "Välj ett rum", "Velg et rom", "Valitse huone", "Escolha uma divisão" },
    { "Pick a category", "Choisissez une catégorie", "Wähle eine Kategorie", "Scegli una categoria", "Elige una categoría", "Kies een categorie", "Vælg en kategori", "Välj en kategori", "Velg en kategori", "Valitse luokka", "Escolha uma categoria" },
    { "Pick a tool", "Choisissez un outil", "Wähle ein Werkzeug", "Scegli uno strumento", "Elige una herramienta", "Kies gereedschap", "Vælg et værktøj", "Välj ett verktyg", "Velg et verktøy", "Valitse työkalu", "Escolha uma ferramenta" },
    { "Buy by room", "Achat par pièce", "Kaufen nach Raum", "Acquista per stanza", "Comprar por habitación", "Kopen per kamer", "Køb efter rum", "Köp efter rum", "Kjøp etter rom", "Osta huoneittain", "Comprar por divisão" },
    { "Buy by function", "Achat par fonction", "Kaufen nach Funktion", "Acquista per funzione", "Comprar por función", "Kopen per functie", "Køb efter funktion", "Köp efter funktion", "Kjøp etter funksjon", "Osta käytön mukaan", "Comprar por função" },
    { "Tap an item to pick it up, then place it on the lot.", "Touchez un article, puis placez-le sur le terrain.", "Tippe einen Artikel an und platziere ihn auf dem Grundstück.", "Tocca un articolo, poi posizionalo sul lotto.", "Toca un artículo y colócalo en el solar.", "Tik een artikel aan en plaats het op de kavel.", "Tryk på en vare, og placer den på grunden.", "Tryck på en vara och placera den på tomten.", "Trykk på en vare og plasser den på tomten.", "Napauta tuotetta ja sijoita se tontille.", "Toque num artigo e coloque-o no lote." },
    { " items, cheapest first", " articles, du moins cher au plus cher", " Artikel, billigste zuerst", " articoli, dal più economico", " artículos, del más barato al más caro", " artikelen, goedkoopste eerst", " varer, billigste først", " varor, billigast först", " varer, billigste først", " tuotetta, halvin ensin", " artigos, do mais barato ao mais caro" },
    { " to spend", " à dépenser", " zum Ausgeben", " da spendere", " para gastar", " te besteden", " at bruge", " att spendera", " å bruke", " käytettävissä", " para gastar" },
    { "Pick an item, then draw or place it.  Game paused.", "Choisissez un article, puis placez-le.  Jeu en pause.", "Artikel wählen, dann zeichnen oder platzieren.  Pause.", "Scegli un articolo e posizionalo.  Gioco in pausa.", "Elige un artículo y colócalo.  Juego en pausa.", "Kies een artikel en plaats het.  Spel gepauzeerd.", "Vælg en vare, og placer den.  Spillet er på pause.", "Välj en vara och placera den.  Spelet är pausat.", "Velg en vare og plasser den.  Spillet er på pause.", "Valitse tuote ja sijoita se.  Peli tauolla.", "Escolha um artigo e coloque-o.  Jogo em pausa." },
    { "Delete", "Effacer", "Löschen", "Elimina", "Borrar", "Wissen", "Slet", "Radera", "Slett", "Poista", "Apagar" },
    { "Erase", "Effacer", "Löschen", "Cancella", "Borrar", "Wissen", "Slet", "Sudda", "Slett", "Pyyhi", "Apagar" },
    { "Room", "Pièce", "Raum", "Stanza", "Cuarto", "Kamer", "Rum", "Rum", "Rom", "Huone", "Divisão" },
    { "Fill", "Remplir", "Füllen", "Riempi", "Rellenar", "Vullen", "Fyld", "Fyll", "Fyll", "Täytä", "Encher" },
    { "Invert", "Inverser", "Umkehren", "Inverti", "Invertir", "Omkeren", "Omvendt", "Invertera", "Omvendt", "Käännä", "Inverter" },
    { "Drag to build walls  (Y delete, X room)", "Glissez pour bâtir des murs  (Y effacer, X pièce)", "Ziehen: Wände bauen  (Y löschen, X Raum)", "Trascina per i muri  (Y elimina, X stanza)", "Arrastra para hacer muros  (Y borrar, X cuarto)", "Sleep om muren te bouwen  (Y wissen, X kamer)", "Træk for at bygge vægge  (Y slet, X rum)", "Dra för att bygga väggar  (Y radera, X rum)", "Dra for å bygge vegger  (Y slett, X rom)", "Vedä seiniä  (Y poista, X huone)", "Arraste para fazer paredes  (Y apagar, X divisão)" },
    { "Tap/drag, hold to continue  (X invert)", "Touchez/glissez, maintenez  (X inverser)", "Tippen/ziehen, halten  (X umkehren)", "Tocca/trascina, tieni premuto  (X inverti)", "Toca/arrastra, mantén  (X invertir)", "Tik/sleep, houd vast  (X omkeren)", "Tryk/træk, hold nede  (X omvendt)", "Tryck/dra, håll kvar  (X invertera)", "Trykk/dra, hold nede  (X omvendt)", "Napauta/vedä, pidä  (X käännä)", "Toque/arraste, mantenha  (X inverter)" },
    { "Drag to dig  (Y delete)", "Glissez pour creuser  (Y effacer)", "Ziehen zum Graben  (Y löschen)", "Trascina per scavare  (Y elimina)", "Arrastra para cavar  (Y borrar)", "Sleep om te graven  (Y wissen)", "Træk for at grave  (Y slet)", "Dra för att gräva  (Y radera)", "Dra for å grave  (Y slett)", "Kaiva vetämällä  (Y poista)", "Arraste para cavar  (Y apagar)" },
    { "Drag to paint  (Y erase, X fill)", "Glissez pour peindre  (Y effacer, X remplir)", "Ziehen zum Malen  (Y löschen, X füllen)", "Trascina per dipingere  (Y cancella, X riempi)", "Arrastra para pintar  (Y borrar, X rellenar)", "Sleep om te verven  (Y wissen, X vullen)", "Træk for at male  (Y slet, X fyld)", "Dra för att måla  (Y sudda, X fyll)", "Dra for å male  (Y slett, X fyll)", "Maalaa vetämällä  (Y pyyhi, X täytä)", "Arraste para pintar  (Y apagar, X encher)" },
    { "Shallow Roof", "Toit plat incliné", "Flaches Satteldach", "Tetto poco inclinato", "Tejado poco inclinado", "Flauw dak", "Svagt hældende tag", "Flackt tak", "Slakt tak", "Loiva katto", "Telhado pouco inclinado" },
    { "Medium Roof", "Toit moyen", "Mittleres Dach", "Tetto medio", "Tejado medio", "Gemiddeld dak", "Middel tag", "Medelbrant tak", "Middels tak", "Keskijyrkkä katto", "Telhado médio" },
    { "Steep Roof", "Toit pentu", "Steiles Dach", "Tetto ripido", "Tejado inclinado", "Steil dak", "Stejlt tag", "Brant tak", "Bratt tak", "Jyrkkä katto", "Telhado íngreme" },
    { "Flat Roof", "Toit plat", "Flachdach", "Tetto piano", "Tejado plano", "Plat dak", "Fladt tag", "Platt tak", "Flatt tak", "Tasakatto", "Telhado plano" },
    { "View", "Vue", "Ansicht", "Vista", "Vista", "Beeld", "Visning", "Vy", "Visning", "Näkymä", "Vista" },
    { "Cheat", "Triche", "Cheat", "Trucco", "Truco", "Cheat", "Snyd", "Fusk", "Juks", "Huijaus", "Batota" },
    { "No relationships yet", "Pas encore de relations", "Noch keine Beziehungen", "Ancora nessuna relazione", "Aún sin relaciones", "Nog geen relaties", "Ingen relationer endnu", "Inga relationer än", "Ingen relasjoner ennå", "Ei vielä suhteita", "Ainda sem relações" },
    { "Select ", "Choisir ", "Auswählen: ", "Seleziona ", "Seleccionar a ", "Selecteer ", "Vælg ", "Välj ", "Velg ", "Valitse ", "Selecionar " },
    { "Language", "Langue", "Sprache", "Lingua", "Idioma", "Taal", "Sprog", "Språk", "Språk", "Kieli", "Idioma" },
    { "Automatic", "Automatique", "Automatisch", "Automatica", "Automático", "Automatisch", "Automatisk", "Automatiskt", "Automatisk", "Automaattinen", "Automático" },
    { "The language changes when you start the game again.", "La langue changera au prochain démarrage du jeu.", "Die Sprache ändert sich beim nächsten Spielstart.", "La lingua cambierà al prossimo avvio del gioco.", "El idioma cambiará al volver a iniciar el juego.", "De taal verandert als je het spel opnieuw start.", "Sproget skifter, når du starter spillet igen.", "Språket ändras när du startar spelet igen.", "Språket endres når du starter spillet på nytt.", "Kieli vaihtuu, kun käynnistät pelin uudelleen.", "O idioma muda quando reiniciar o jogo." },
    { "Autonomy", "Autonomie", "Eigenständigkeit", "Autonomia", "Autonomía", "Autonomie", "Selvstændighed", "Självständighet", "Selvstendighet", "Itsenäisyys", "Autonomia" },
    { "Saving...", "Sauvegarde...", "Speichern...", "Salvataggio...", "Guardando...", "Opslaan...", "Gemmer...", "Sparar...", "Lagrer...", "Tallennetaan...", "A guardar..." },
    { "Please do not turn off the power.", "N'éteignez pas la console.", "Bitte nicht ausschalten.", "Non spegnere la console.", "No apagues la consola.", "Zet het systeem niet uit.", "Sluk ikke for konsollen.", "Stäng inte av konsolen.", "Ikke slå av konsollen.", "Älä sammuta konsolia.", "Não desligue a consola." },
    { "Move In", "Emménager", "Einziehen", "Trasloca", "Mudarse", "Intrekken", "Flyt ind", "Flytta in", "Flytt inn", "Muuta", "Mudar-se" },
    { "Build", "Construire", "Bauen", "Costruisci", "Construir", "Bouwen", "Byg", "Bygg", "Bygg", "Rakenna", "Construir" },
    { "Nobody lives here. Move a family in, or build and furnish the lot first?", "Personne n'habite ici. Installer une famille, ou d'abord construire et meubler ?", "Hier wohnt niemand. Familie einziehen lassen oder erst bauen und einrichten?", "Qui non abita nessuno. Trasferire una famiglia o prima costruire e arredare?", "Aquí no vive nadie. ¿Mudar a una familia o construir y amueblar primero?", "Hier woont niemand. Een gezin laten intrekken of eerst bouwen en inrichten?", "Her bor ingen. Skal en familie flytte ind, eller vil du bygge og møblere først?", "Här bor ingen. Flytta in en familj, eller bygg och möblera först?", "Her bor det ingen. Flytte inn en familie, eller bygge og møblere først?", "Täällä ei asu ketään. Muutetaanko perhe tänne vai rakennetaanko ensin?", "Ninguém vive aqui. Mudar uma família ou construir e mobilar primeiro?" },
    { "No outfits to choose from.", "Aucune tenue à choisir.", "Keine Kleidung zur Auswahl.", "Nessun abito da scegliere.", "No hay ropa para elegir.", "Geen kleding om uit te kiezen.", "Intet tøj at vælge imellem.", "Inga kläder att välja bland.", "Ingen klær å velge mellom.", "Ei vaatteita valittavana.", "Não há roupas para escolher." },
    { "Made by the family", "Préparé par la famille", "Von der Familie hergestellt", "Creato dalla famiglia", "Hecho por la familia", "Door het gezin gemaakt", "Lavet af familien", "Gjort av familjen", "Laget av familien", "Perheen tekemä", "Feito pela família" },
    { "Not made yet", "Pas encore préparé", "Noch nicht hergestellt", "Non ancora creato", "Aún sin hacer", "Nog niet gemaakt", "Ikke lavet endnu", "Inte gjort än", "Ikke laget ennå", "Ei vielä tehty", "Ainda não feito" },
    { "Tap to skip", "Touchez pour passer", "Tippen zum Überspringen", "Tocca per saltare", "Toca para saltar", "Tik om over te slaan", "Tryk for at springe over", "Tryck för att hoppa över", "Trykk for å hoppe over", "Ohita napauttamalla", "Toque para saltar" },
    { "Needs a pool ladder", "Il faut une échelle de piscine", "Braucht eine Poolleiter", "Serve una scaletta da piscina", "Falta una escalera de piscina", "Zwembadtrap nodig", "Mangler en poolstige", "Poolstege saknas", "Mangler bassengstige", "Allastikkaat puuttuvat", "Falta uma escada de piscina" },
    { "Files of this neighborhood were missing on the SD card. They were restored from the original game.",
      "Des fichiers de ce quartier manquaient sur la carte SD. Ils ont été restaurés à partir du jeu d'origine.",
      "Dateien dieser Nachbarschaft fehlten auf der SD-Karte. Sie wurden aus dem Originalspiel wiederhergestellt.",
      "Mancavano dei file di questo quartiere sulla scheda SD. Sono stati ripristinati dal gioco originale.",
      "Faltaban archivos de este barrio en la tarjeta SD. Se han restaurado del juego original.",
      "Er ontbraken bestanden van deze buurt op de SD-kaart. Ze zijn hersteld vanuit het originele spel.",
      "Der manglede filer til dette kvarter på SD-kortet. De er gendannet fra det originale spil.",
      "Filer för det här området saknades på SD-kortet. De har återställts från originalspelet.",
      "Filer for dette nabolaget manglet på SD-kortet. De er gjenopprettet fra originalspillet.",
      "Tämän naapuruston tiedostoja puuttui SD-kortilta. Ne palautettiin alkuperäisestä pelistä.",
      "Faltavam ficheiros deste bairro no cartão SD. Foram restaurados a partir do jogo original." },
    { "Head", "Tête", "Kopf", "Testa", "Cabeza", "Hoofd", "Hoved", "Huvud", "Hode", "Pää", "Cabeça" },
    { "Body", "Corps", "Körper", "Corpo", "Cuerpo", "Lichaam", "Krop", "Kropp", "Kropp", "Vartalo", "Corpo" },
    { "Random", "Aléatoire", "Zufall", "Casuale", "Al azar", "Willekeurig", "Tilfældig", "Slumpa", "Tilfeldig", "Satunnainen", "Aleatório" },
    { "Tap the  +  button on the touch screen", "Touchez le bouton  +  sur l'écran tactile", "Tippe auf dem Touchscreen auf  +", "Tocca il pulsante  +  sul touch screen", "Toca el botón  +  en la pantalla táctil", "Tik op de knop  +  op het touchscreen", "Tryk på knappen  +  på touchskærmen", "Tryck på knappen  +  på pekskärmen", "Trykk på knappen  +  på berøringsskjermen", "Napauta kosketusnäytön painiketta  +", "Toca no botão  +  no ecrã tátil" },
    { "The slide only works with a pool ladder.", "Le toboggan exige une échelle de piscine.", "Die Rutsche braucht eine Poolleiter.", "Lo scivolo richiede una scaletta da piscina.", "El tobogán necesita una escalera de piscina.", "De glijbaan werkt alleen met een zwembadtrap.", "Rutsjebanen kræver en poolstige.", "Rutschkanan kräver en poolstege.", "Sklien krever en bassengstige.", "Liukumäki vaatii allastikkaat.", "O escorrega precisa de uma escada de piscina." },
    { "Drag to plant grass", "Glissez pour semer l'herbe", "Ziehen, um Gras zu säen", "Trascina per seminare l'erba", "Arrastra para plantar césped", "Sleep om gras te zaaien", "Træk for at så græs", "Dra för att så gräs", "Dra for å så gress", "Kylvä ruohoa vetämällä", "Arraste para plantar relva" },
    { "Drag across to level", "Glissez pour aplanir", "Ziehen zum Ebnen", "Trascina per livellare", "Arrastra para nivelar", "Sleep om vlak te maken", "Træk for at udjævne", "Dra för att jämna", "Dra for å jevne ut", "Tasoita vetämällä", "Arraste para nivelar" },
    { "Pick raise, lower or level.", "Choisissez monter, creuser ou aplanir.", "Anheben, absenken oder ebnen wählen.", "Scegli alza, abbassa o livella.", "Elige subir, bajar o nivelar.", "Kies ophogen, verlagen of vlak maken.", "Vælg hæv, sænk eller udjævn.", "Välj höj, sänk eller jämna.", "Velg hev, senk eller jevn ut.", "Valitse nosto, lasku tai tasoitus.", "Escolha subir, baixar ou nivelar." },
    { "Pick the pool or the water tool.", "Choisissez la piscine ou l'eau.", "Pool oder Wasser wählen.", "Scegli la piscina o l'acqua.", "Elige la piscina o el agua.", "Kies het zwembad of het water.", "Vælg pool eller vand.", "Välj pool eller vatten.", "Velg basseng eller vann.", "Valitse allas tai vesi.", "Escolha a piscina ou a água." },
    { "There is a new version", "Nouvelle version disponible", "Neue Version verfügbar", "Nuova versione disponibile", "Hay una versión nueva", "Er is een nieuwe versie", "Der er en ny version", "Det finns en ny version", "Det finnes en ny versjon", "Uusi versio saatavilla", "Há uma versão nova" },
    { "Yours: ", "La vôtre : ", "Deine: ", "La tua: ", "La tuya: ", "Die van jou: ", "Din: ", "Din: ", "Din: ", "Nykyinen: ", "A sua: " },
    { "New: ", "Nouvelle : ", "Neu: ", "Nuova: ", "Nueva: ", "Nieuw: ", "Ny: ", "Ny: ", "Ny: ", "Uusi: ", "Nova: " },
    { "Your homes and saves stay as they are.", "Vos maisons et sauvegardes restent telles quelles.", "Deine Häuser und Spielstände bleiben erhalten.", "Case e salvataggi restano come sono.", "Tus casas y partidas se conservan.", "Je huizen en opgeslagen spellen blijven bewaard.", "Dine huse og gemte spil bevares.", "Dina hus och sparade spel behålls.", "Husene og lagrede spill beholdes.", "Talosi ja tallennuksesi säilyvät.", "As suas casas e jogos ficam como estão." },
    { "Download now", "Télécharger", "Jetzt laden", "Scarica ora", "Descargar", "Downloaden", "Hent nu", "Hämta nu", "Last ned nå", "Lataa nyt", "Transferir" },
    { "Later", "Plus tard", "Später", "Più tardi", "Más tarde", "Later", "Senere", "Senare", "Senere", "Myöhemmin", "Mais tarde" },
    { "Downloading...", "Téléchargement...", "Wird geladen...", "Scaricamento...", "Descargando...", "Downloaden...", "Henter...", "Hämtar...", "Laster ned...", "Ladataan...", "A transferir..." },
    { "Installing... do not turn off the console.", "Installation... n'éteignez pas la console.", "Installation... Konsole nicht ausschalten.", "Installazione... non spegnere la console.", "Instalando... no apagues la consola.", "Installeren... zet de console niet uit.", "Installerer... sluk ikke konsollen.", "Installerar... stäng inte av konsolen.", "Installerer... ikke slå av konsollen.", "Asennetaan... älä sammuta konsolia.", "A instalar... não desligue a consola." },
    { "B: cancel", "B : annuler", "B: abbrechen", "B: annulla", "B: cancelar", "B: annuleren", "B: annuller", "B: avbryt", "B: avbryt", "B: peruuta", "B: cancelar" },
    { "The download did not finish. Nothing was changed.", "Téléchargement interrompu. Rien n'a été modifié.", "Der Download wurde nicht fertig. Nichts wurde geändert.", "Download non completato. Nulla è cambiato.", "La descarga no terminó. No se ha cambiado nada.", "De download is niet afgerond. Er is niets veranderd.", "Hentningen blev ikke færdig. Intet er ændret.", "Hämtningen blev inte klar. Inget har ändrats.", "Nedlastingen ble ikke fullført. Ingenting er endret.", "Lataus ei valmistunut. Mitään ei muutettu.", "A transferência não terminou. Nada foi alterado." },
    { "The download was damaged. Nothing was changed.", "Fichier endommagé. Rien n'a été modifié.", "Der Download war beschädigt. Nichts wurde geändert.", "Il file era danneggiato. Nulla è cambiato.", "La descarga estaba dañada. No se ha cambiado nada.", "De download was beschadigd. Er is niets veranderd.", "Filen var beskadiget. Intet er ændret.", "Filen var skadad. Inget har ändrats.", "Filen var skadet. Ingenting er endret.", "Tiedosto oli viallinen. Mitään ei muutettu.", "O ficheiro estava danificado. Nada foi alterado." },
    { "The new version could not be installed.", "Impossible d'installer la nouvelle version.", "Die neue Version konnte nicht installiert werden.", "Impossibile installare la nuova versione.", "No se pudo instalar la versión nueva.", "De nieuwe versie kon niet worden geïnstalleerd.", "Den nye version kunne ikke installeres.", "Den nya versionen kunde inte installeras.", "Den nye versjonen kunne ikke installeres.", "Uutta versiota ei voitu asentaa.", "Não foi possível instalar a versão nova." },
    { "The new version is installed", "Mise à jour terminée", "Update fertig", "Aggiornamento completato", "Actualización terminada", "De update is klaar", "Opdateringen er klar", "Uppdateringen är klar", "Oppdateringen er klar", "Päivitys on valmis", "Atualização concluída" },
    { "The game now starts again.", "Le jeu va redémarrer.", "Das Spiel startet jetzt neu.", "Il gioco ora si riavvia.", "El juego se reinicia ahora.", "Het spel start nu opnieuw.", "Spillet starter nu igen.", "Spelet startar nu om.", "Spillet starter nå på nytt.", "Peli käynnistyy nyt uudelleen.", "O jogo vai reiniciar." },
    { "Look for updates", "Rechercher les mises à jour", "Nach Updates suchen", "Cerca aggiornamenti", "Buscar actualizaciones", "Zoeken naar updates", "Søg efter opdateringer", "Sök efter uppdateringar", "Se etter oppdateringer", "Etsi päivityksiä", "Procurar atualizações" },
    { "At the start, over Wi-Fi. You are always asked first.", "Au démarrage, en Wi-Fi. On vous demande toujours d'abord.", "Beim Start über WLAN. Du wirst immer zuerst gefragt.", "All'avvio, via Wi-Fi. Ti viene sempre chiesto prima.", "Al iniciar, por Wi-Fi. Siempre se te pregunta antes.", "Bij het starten, via wifi. Er wordt altijd eerst gevraagd.", "Ved start, over Wi-Fi. Du bliver altid spurgt først.", "Vid start, via wifi. Du tillfrågas alltid först.", "Ved start, over Wi-Fi. Du blir alltid spurt først.", "Käynnistyksessä Wi-Fin kautta. Lupa kysytään aina ensin.", "Ao iniciar, por Wi-Fi. É sempre pedida autorização." },
    { "Something is in the way", "Quelque chose gêne", "Etwas ist im Weg", "Qualcosa è d'intralcio", "Algo estorba", "Er staat iets in de weg", "Noget er i vejen", "Något är i vägen", "Noe er i veien", "Jokin on tiellä", "Algo está no caminho" }
};

std::string Tr(const char* english) {
    int col = 0;
    switch (Current()) {
        case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: col = Current() - 2; break;
        case 14: col = 10; break;
        default: return english;
    }
    for (auto& row : kText) if (strcmp(row[0], english) == 0) return ToLatin1(row[col]);
    return english;
}

}}
