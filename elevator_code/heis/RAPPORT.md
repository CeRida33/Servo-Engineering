# Heiskode – endringer, krav og testplan

Gjelder `heis.ino` (Arduino Mega 2560, All in One Servo Lab). Linjenumrene viser til filen slik den er levert.

Koden kompilerer for Arduino Mega uten advarsler. På laben er den bare kjørt så langt at `ENCODER_SIGN` måtte snus; resten av testplanen gjenstår. `dac.h` var ikke installert der den ble kompilert, så kompileringen brukte en tom erstatning for `dac_init()` og `set_dac()`.

| | Før | Etter |
|---|---|---|
| Flash | 8042 byte | 8108 byte |
| RAM | 537 byte | 374 byte |

Flash er nesten uendret selv om encoder, tidsfrist, feiltilstand og venting før snu er lagt til. RAM gikk ned fordi `Serial` bare kompileres inn når `DEBUG` er 1.

---

## 1. Endringsliste

### Endret

- **Posisjonen kommer fra motorencoderen, ikke fra tid.** `startOneFloorMove()` setter `targetCount = (currentFloor + direction) * COUNTS_PER_FLOOR`. `MOVING` er framme når `motorCount >= targetCount` (opp) eller `<= targetCount` (ned).
  *Hvorfor:* Tid gir ingen kontroll på hvor kupeen faktisk er, og feilen vokser for hver tur. Målet regnes fra etasje 1, så et lite overskudd ved én stopp blir rettet opp på neste tur.
- **`encoderInterrupt()` og `transitionTable` er flyttet** fra panelencoderen (pinne 18/19) til motorencoderen (pinne 20/21). De teller nå `volatile long motorCount`.
- **`motorCount` leses i `ATOMIC_BLOCK`** via `readMotorCount()`.
  *Hvorfor:* En `long` er 4 byte, og interruptet kan endre den midt i lesingen.
- **`ENCODER_SIGN = -1`.** Første tur opp med 1 stoppet med `FEIL: feil vei`, altså gikk tellingen ned mens motoren kjørte opp.
  *Hvorfor:* Rekkefølgen på A og B er ukjent, og motorkontakten kan stå begge veier (Servo Lab-rapporten, avsnitt 3.10).
- **Startretningen er `direction = 1` (OPP)**, som i UML v4.
- **Heisen venter til den står stille, både før døra åpner og før den snur.** `startStopping(openDoor)` slår av motoren og går til den nye tilstanden `STOPPING`. Når tellingen har endret seg høyst `STILL_COUNTS` (2) i løpet av `SETTLE_MS` (100 ms), åpnes døra (`openDoor = true`) eller heisen går tilbake til `DECIDE` i ny retning (`openDoor = false`). Bryteren lagres i `openAfterStop`.
  *Hvorfor:* Svinghjulet ruller ca. 7 motorrunder etter bremsing (11 500 o/min × 180/255 × τ 50 ms ≈ 430 tellinger). Døra skal ikke åpne mens det skjer (SAF 8), og motoren skal ikke reversere i fart. UML-en sier det samme: snu med motoren STOPPED.
- **`startOpening()` slår ikke av motoren lenger**, fordi det gjøres i `startStopping()`.
- **`writeDoorStep()` slår ikke av spolene før hvert steg.** `releaseDoor()` er fjernet derfra, og halvstegtabellene er gjort til globale konstanter. Selve tabellen er uendret.
  *Hvorfor:* Det gir fire færre pinneskrivinger per steg. Tabellen setter enable selv.
- **`readFloorButtons()` leser joystick Y bare når en knapp trykkes**, ikke på hver runde.
  *Hvorfor:* `analogRead` tar ca. 0,1 ms.
- **`updateDisplay()` tegner bare når `displayDirty` er sann.** Den faste oppfriskingen hver 250 ms er fjernet. Hver linje skrives én gang med mellomrom bak (`printLine()`), i stedet for først mellomrom og så tekst.
  *Hvorfor:* LCD-en bruker ca. 0,2 ms per tegn, og hele `loop()` venter mens den skriver. Nå skrives halvparten så mange tegn, og bare når noe er endret.
- **Nytt innhold på LCD:**
  - Linje 1: `Etg:3 Dor:LUKKET`. Dørtilstanden er LUKKET, HALV eller APEN (REQ 7).
  - Linje 2: status (`Kjorer OPP`, `Stopper`, `Dor apner`, `Ledig`, `FEIL: …`). `Trykk = bekreft` er erstattet av `Ledig`.
- **Pinner for knapper og LED følger labheftet:** knapper 22–26 og LED 49–45. SW0 (pinne 22) og LED-0 (pinne 49) er etasje 1. Instruksjonen hadde 29–25 og 42–46. Se antakelse 8.
- **`#include "dac.h"` i stedet for `<dac.h>`.**
  *Hvorfor:* Med anførselstegn finner kompilatoren `dac.h` i sketch-mappen. Ligger den ikke der, leter den videre i de installerte bibliotekene.
- **Pinne 4 har fått navnet `LCD_BACKLIGHT`** (bakgrunnslyset, ifølge Servo Lab-rapporten fig. 4.18) og settes med `digitalWrite`.
- **`DECAY_PIN` settes LOW én gang i `setup()`**, i stedet for ved hver kjøring.

### Lagt til

- **Tilstandene `STOPPING` og `FAULT`**, og flagget `openAfterStop`.
- **Tidsfrist og feil vei-sjekk i `MOVING`:**
  - Kommer kupeen ikke fram innen `MOVE_TIMEOUT_MS` (5000 ms), vises `FEIL: tidsfrist`.
  - Går tellingen mer enn `WRONG_WAY_COUNTS` (200) feil vei, vises `FEIL: feil vei`.

  I begge tilfellene stopper `enterFault()` motoren, og heisen står til den resettes. `travelStarted` er beholdt, men brukes nå bare til tidsfristen.
- **`Ugyldig valg`** vises i ca. 1 s ved OPP i etasje 5 eller NED i etasje 1 (REQ 9 og 10).
- **`#define DEBUG 0`.** Settes den til 1, skrives `motorCount` og `targetCount` til Serial (9600) hvert 200 ms. Den brukes i testplanen.
- **Korte norske kommentarer** ved hver funksjon og ved de viktige konstantene.

### Fjernet

- **Panelencoderen (pinne 18, 19 og 2):** `readEncoderSelection`, `readEncoderConfirm`, `selectedFloor`, `partialCount`, `previousCount`, `lastConfirmReading`, `stableConfirmPressed`, `confirmChanged`, `ENCODER_BUTTON`, den gamle `COUNTS_PER_FLOOR = 4` og `Velg:` på LCD.
- **Feilsøkingsutskriften:** `monitorJoystick`, `JOY_X`, `xValue` og den globale `yValue`.
- **`motorRunning`.** `state == MOVING` brukes i stedet.
- **`FLOOR_TRAVEL_MS`** som måte å finne posisjonen på.
- **`lastDisplay`** og den faste oppfriskingen hver 250 ms.

---

## 2. Kravtabell

| Krav | Hva kravet sier | Hvor i koden |
|---|---|---|
| REQ 1 | Heisen går opp og ned | `startOneFloorMove()` l. 266–280: `PHASE_PIN` settes etter `direction`, PWM på `PWM_PIN` |
| REQ 2 | Fast antall etasjer | `const byte FLOORS = 5` l. 15 |
| REQ 3 | Heisen har alltid retning opp eller ned | `int direction` er 1 eller −1 (l. 92), blir aldri 0. Snus bare i `DECIDE` (l. 340) |
| REQ 4 | Motoren er WINDING, UNWINDING eller STOPPED | WINDING/UNWINDING: `MOVING` med `direction` 1/−1, l. 275–276. STOPPED: `stopCabin()` l. 236 (PWM 0, decay LOW = brems) |
| REQ 5 | Opp én etasje hvis ikke øverst | `startOneFloorMove()`: grensesjekk l. 270, mål l. 273. Framme i `MOVING` l. 354–355 (`currentFloor += direction`) |
| REQ 6 | Ned én etasje hvis ikke nederst | Samme kode som REQ 5 med `direction = -1` (`nextFloor < 0` stoppes l. 270) |
| REQ 7 | Døra er OPEN, HALF eller CLOSED | `doorPosition`: 0 = lukket, 1–199 = halv, 200 = åpen (l. 110, `updateDoor()` l. 298). Vises på LCD med `doorText()` l. 406 |
| SAF 8 | Døra er lukket når kupeen beveger seg | `startOneFloorMove()` kjører ikke hvis `doorPosition != 0` (l. 267). Døra startes bare fra `STOPPING` når encoderen står stille (l. 365–381). `enterFault()` stopper motoren (l. 283) |
| REQ 9 | OPP-knapp i alle etasjer unntatt øverste | `readFloorButtons()` l. 214 (`f < FLOORS - 1`). Ellers `Ugyldig valg`, l. 218 |
| REQ 10 | NED-knapp i alle etasjer unntatt nederste | `readFloorButtons()` l. 216 (`f > 0`). Ellers `Ugyldig valg`, l. 218 |
| REQ 11 | En heisknapp per etasje | Joystick i midten gir `bCab[f]`, l. 212 |
| REQ 12 | Stopp og åpne døra når det er et anrop i etasjen | `DECIDE`: `stopHere()` (l. 151) fører til `startStopping(true)` (l. 336), så `STOPPING` og `OPENING` |
| REQ 13 | Anropene slettes når døra er helt åpen | `clearButtonsHere()` kalles i `updateDoor()` når `doorPosition` når 200 (l. 317) |
| REQ 14 | Ikke forlat en etasje som har anrop | `DECIDE` sjekker `stopHere()` før `requestAhead()` (l. 335–338). Et anrop i motsatt retning her fanges av `requestOpposite()` (l. 165). Se antakelse 3 |
| REQ 15 | Stå stille når det ikke er anrop | `DECIDE`, siste `else`: `stopCabin()` (l. 343). Døra forblir lukket |
| REQ 16 | Bytt retning bare når det ikke er anrop i samme retning, men noen i motsatt | Rekkefølgen i `DECIDE`: `requestAhead()` (l. 337) sjekkes før `requestOpposite()` (l. 339). Retningen snus (l. 340), og `startStopping(false)` (l. 341) venter til heisen står stille |

---

## 3. Testplan

**Før testene:**
- Last opp med `DEBUG 0`, med mindre testen sier noe annet.
- Sett et tapemerke på svinghjulet til DC-motoren.
- Trykk reset. Der svinghjulet står da, er etasje 1 (`motorCount = 0`).

| # | Test | Slik gjør du det | Forventet resultat | OK |
|---|---|---|---|---|
| 1 | Encoderen teller opp når phase = HIGH | Sett `DEBUG 1` og åpne Serial Monitor (9600). Joystick i midten, trykk knappen for etasje 2. | Første tall øker mot 8384, og LCD viser `Kjorer OPP`. Synker tallet i stedet, stopper heisen med `FEIL: feil vei`. Snu da `ENCODER_SIGN` og test på nytt. | |
| 2 | Én etasje = én svinghjulsrunde | Kjør fra etasje 1 til 2 og følg tapemerket. | Merket går nøyaktig én runde, pluss det svinghjulet ruller etter bremsing (ca. 5 % av en runde). Går det *t* runder, sett `COUNTS_PER_FLOOR = 8384 / t`. | |
| 3 | Posisjonen glir ikke over tid | Kjør 1 → 5 → 1 tre ganger. | Tapemerket kommer tilbake til samme sted i etasje 1. Med `DEBUG 1` er tellingen i etasje 1 nær 0 hver gang. | |
| 4 | Heisknapp | Joystick i midten, trykk etasje 4. | Kjører til 4, viser `Stopper`, så går døra fra `Dor:HALV` til `Dor:APEN`. Etter 4 s lukker den, og LCD viser `Ledig`. LED-en for etasje 4 (pinne 46) lyser. | |
| 5 | Etasjeknapp OPP | Fra etasje 4: joystick opp, trykk etasje 2. | Heisen går ned til 2, åpner døra og viser `Dor APEN OPP`. | |
| 6 | Etasjeknapp NED | Fra etasje 1: joystick ned, trykk etasje 4. | Heisen går opp til 4, åpner døra og viser `Dor APEN NED`. | |
| 7 | Ugyldige valg | Joystick opp + etasje 5. Deretter joystick ned + etasje 1. | `Ugyldig valg` i ca. 1 s, og heisen kjører ikke. | |
| 8 | Samlekjøring (REQ 12, 14, 16) | Fra etasje 1: heisknapp 5, og NED i etasje 3. | Heisen kjører forbi 3 uten å stoppe, stopper i 5, snur og stopper i 3. | |
| 9 | Døra er aldri åpen mens motoren går (SAF 8) | Se på svinghjulet og dørmotoren. Trykk nye knapper mens døra står åpen. | Døra starter først når svinghjulet har stått stille ca. 0,1 s. Motoren starter først når LCD viser `Dor:LUKKET`. | |
| 10a | Tidsfrist, trygg variant | Sett `MOVE_TIMEOUT_MS = 500` midlertidig og trykk etasje 2. | `FEIL: tidsfrist`, og motoren står til reset. Sett verdien tilbake til 5000 etterpå. | |
| 10b | Tidsfrist, hold svinghjulet | Trykk etasje 2 og brems svinghjulet med en klut eller hanske. | `FEIL: tidsfrist` etter 5 s, og motoren stopper. **NB:** Giret er 131:1, så motoren kan gi stort moment. Ikke hold fingrene mot kanten, og slipp hvis det tar tak. | |
| 11 | Feil vei | Snu `ENCODER_SIGN` med vilje og trykk etasje 2. | `FEIL: feil vei` etter ca. 200 tellinger, altså ca. 9° på svinghjulet. | |
| 12 | Reset etter feil | Når heisen står i `FEIL`: vri svinghjulet tilbake til tapemerket for etasje 1 og trykk reset. | Heisen starter i etasje 1 med `Ledig`, og tapemerket stemmer igjen. | |
| 13 | Snu uten å reversere i fart | Fra etasje 1: heisknapp 3. Mens den kjører, trykk NED i etasje 3 og heisknapp 1. | I etasje 3 viser LCD `Stopper`, svinghjulet står helt stille, og først da åpner døra. Etter lukking kjører heisen ned til 1 uten `FEIL`. | |

---

## 4. Antakelser og spørsmål

1. **Pinner for motorencoderen.** Labheftet (avsnitt 1.7) sier D21 og D22, men D22 har ikke interrupt. Koden bruker 20 og 21, slik instruksjonen sier og koblingsskjemaet viser (fig. 4.16).
2. **Encoderen sitter på motorakselen, før giret.** Det gir 64 tellinger per motorrunde og 8384 per svinghjulsrunde. Test 2 bekrefter dette.
3. **REQ 14, et spørsmål til faglærer.** Koden regner et anrop som noe som skal betjenes her når det er en heisknapp, eller en etasjeknapp i samme retning som heisen kjører. Et NED-anrop i en etasje heisen passerer på vei opp, blir betjent på vei ned. Mener faglærer at *alle* anrop i etasjen skal betjenes før heisen går videre, må `DECIDE` endres. Det er ikke gjort, fordi instruksjonen sier at logikken skal beholdes.
4. **Etter `FAULT` hjelper bare reset, og reset nullstiller `motorCount`.** Der svinghjulet står når du trykker reset, blir etasje 1. Vri det derfor tilbake til tapemerket for etasje 1 før reset, ellers stemmer ikke etasjene med merket lenger.
5. **`releaseDoor()` før hvert steg er fjernet**, slik instruksjonen ba om. Uten den skrives fasen noen mikrosekunder før enable ved noen av stegene. Med den var spolene strømløse omtrent like lenge ved hvert steg. Begge deler er ubetydelig: på så kort tid endrer strømmen i en spole på 3 mH seg bare ca. 0,03 A.
6. **Encoderpinnene er satt til `INPUT_PULLUP`.** Har kortet egne pull-up-motstander, gjør dette ingenting.
7. **LCD-en blokkerer `loop()` i ca. 8 ms når den tegnes på nytt.** Encoderen telles i interrupt, så ingen tellinger mistes. Trykkes en knapp akkurat idet heisen kommer fram, kan ankomsten oppdages litt for sent: under 1 % av en etasje. Fordi målet regnes fra etasje 1, hoper ikke dette seg opp.
8. **Pinnene for knapper og LED er endret** fra instruksjonens 29–25 og 42–46 til 22–26 og 49–45, slik at etasje 1 er SW0 og LED-0 i labheftet. Begrunnelsen må bekreftes av den som gjorde endringen, og pinnetabellen i rapporten må oppdateres.
9. **Heisen stopper litt forbi etasjen.** Svinghjulet ruller ca. 430 tellinger etter bremsing, ca. 5 % av en etasje. Fordi målet regnes fra etasje 1, vokser ikke feilen. Til diskusjon: en P-regulator som bremser ned mot målet ville gitt presis stopp (labheftet, oppgave 8.5).
10. **Om snu-feilen i gjennomgangen.** Med koden slik den var, kunne heisen i praksis ikke snu i fart. For å kjøre opp til en etasje må det finnes et anrop der eller høyere, og anrop slettes først når døra åpner. Er det et NED-anrop i ankomstetasjen, snur heisen og går via `STOPPING` før døra åpner. Sikkerheten hvilte likevel på en antakelse som ikke sto noe sted i koden, og koden fulgte ikke UML-en. Nå venter `startStopping(false)` alltid til heisen står stille før den snur.
