# CASIBARI: het contract

Vraag van 28 december 2026: een spelletje voor Labs waarin je met
een rood happertje groene veldjes opeet, waarin ronde stenen vallen en waarin
soms iets ontploft, in de stijl van Supaplex. Eigen naam, tekeningen en velden.

## De drie regels

- **Erin:** een veld als tekst, en per tik een richting, een hap of een bom.
- **Eruit:** het veld na die tik en wat er gebeurde. Dezelfde invoer geeft altijd
  dezelfde uitkomst.
- **Kan het niet:** een veld dat te groot is, scheef is, een open rand heeft, een
  onbekend teken bevat of niet precies een speler heeft, wordt geweigerd. Het
  spel dat liep, blijft dan zoals het was.

## Beloften aan de speler

| Nr | Belofte |
|---|---|
| 1 | Groen eet je op door erin te lopen. Muren en stenen niet. |
| 2 | Een kei of goudklomp zonder steun wiebelt een tik en valt dan. |
| 3 | Een kei op een andere ronde steen rolt opzij als daar plaats is. |
| 4 | Een vallende kei doodt je. Een kei die stil boven je hoofd ligt niet. |
| 5 | Een kei of kruitvat duw je opzij als erachter plaats is, na een tik leunen. |
| 6 | Een ontploffing raakt drie bij drie vakken. Rots, de poort en sloten blijven staan. |
| 7 | Een kruitvat ontploft als het valt en landt, of als er iets op valt. Kruit steekt kruit aan. |
| 8 | Krabben en dwaallichten volgen de wand. Raken ze je, dan is het voorbij. |
| 9 | Een getroffen dwaallicht laat negen klompjes goud achter, een krab niets. |
| 10 | Een pijlpoort laat je maar een kant op door. |
| 11 | Dynamiet dat je neerlegt, ontploft na 16 tikken, ook als je blijft staan. |
| 12 | De poort gaat open bij genoeg goud, en niet eerder. |
| 13 | Is er te weinig goud over om te winnen, dan zegt het spel dat. |
| 14 | Elk veld is uit te spelen. Per veld ligt daar een nagespeelde route van. |
| 15 | Pak je een kompassteen, dan valt alles voortaan de kant op die de pijl wijst: omlaag, omhoog, naar links of naar rechts. De steen is daarna op. |
| 16 | Duwen kan alleen dwars op de kant waar de keien heen vallen. |
| 17 | Met zware laarzen val je zelf ook, dezelfde kant op als de keien. Pak je nog een paar, dan ben je weer licht. Van vallen ga je niet af. |
| 18 | Met zware laarzen klim je alleen door iets te eten of te pakken. Door de lucht omhoog kan niet. |
| 19 | Een slot gaat open met een sleutel, en die is dan op. Zonder sleutel blijft het dicht, ook na een knal. |
| 20 | Met de knop Hap eet je zonder te lopen, ook op een aanraakscherm: Hap vasthouden met de ene duim, vegen met de andere. Laat je Hap eerst los, dan loop je niet alsnog door. Een korte tik zet Hap vast, nog een tik zet hem uit. |

Elke belofte heeft een test in `tests/casibari_test.cpp` met hetzelfde nummer. Belofte 20 gaat over de
bediening en staat in `tests/casibari_app_test.cpp` en `tests/casibari_web_test.cjs`.
De uitkomsten daarin zijn met de hand uitgeschreven, niet uit de code gehaald.

## Het grafische contract

`src/apps/casibari/design.svg` tekent elk scherm, en de beloften 1 tot en met 12
en 15 tot en met 19 als een plaatje van voor en na. Belofte 13 staat er als scherm in, belofte 14 als
de route door veld 1, belofte 20 als knop in het spelscherm. De plaatjes staan in `tests/casibari/cards.h`: de tekening
wordt daaruit gemaakt, en `tests/casibari_test.cpp` speelt elk plaatje na met de
echte spelregels. Klopt er een niet, dan is de test rood. Na een wijziging:
`python3 tools/build_casibari.py design`.

De schermen zelf zijn een schets. Of de app er zo uitziet, bekijkt een mens aan
de beelden die `tests/casibari_app_test.cpp` maakt.

## Niet beloofd

Een route die `tests/casibari/solver.cpp` vindt, bewijst dat een veld kan. Hij
zegt niets over hoe moeilijk of leuk het is; dat beoordeelt een speler.
Geheugen en snelheid op een echte Tab5 zijn niet gemeten.
