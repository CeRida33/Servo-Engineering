#include <LiquidCrystal.h>
#include "dac.h"  // dac.h/dac.cpp i sketch-mappen (finnes ogsa som bibliotek)
#include <util/atomic.h>

// Heis med 5 etasjer pa All in One Servo Lab (Arduino Mega 2560).
// DC-motoren er heisen. Posisjonen males med motorencoderen:
// en etasje = en runde pa svinghjulet. Stepmotoren er dora.
// Oppstart: kupeen star i etasje 1 med lukket dor. Det finnes ingen
// etasjesensor, sa motorCount = 0 ved oppstart betyr etasje 1.

#define DEBUG 0  // 1 = skriv motorCount til Serial (9600) for kalibrering

// ---------- PINNER OG KONSTANTER ----------

const byte FLOORS = 5;
// Pinnene folger labheftet: SW0 = pinne 22 og LED-0 = pinne 49 er etasje 1.
const byte BUTTONS[FLOORS] = {22, 23, 24, 25, 26};     // Etasje 1-5
const byte FLOOR_LEDS[FLOORS] = {49, 48, 47, 46, 45};  // Lyser i etasjen heisen er i

// Joystick Y velger OPP/NED for etasjeknapp. Midten (dodsonen) = heisknapp.
const byte JOY_Y = A2;
const bool JOYSTICK_UP_IS_HIGH = true;
const int JOY_LOW = 350;
const int JOY_HIGH = 674;

// Motorencoder: Hall, 16 poler, gir 131:1, pa interruptpinnene 20 og 21.
const byte ENCODER_A = 20;
const byte ENCODER_B = 21;
// -1 fordi tellingen gikk NED nar heisen kjorte OPP pa var lab:
// med 1 stoppet forste tur opp med "FEIL: feil vei". Bekreft med DEBUG 1.
const int ENCODER_SIGN = -1;
// Alle flanker pa begge kanaler (overgangstabell): 64 tellinger per
// motorrunde x 131 = 8384 tellinger per svinghjulsrunde = en etasje.
const long COUNTS_PER_FLOOR = 8384;

// DC-motor (DRV8840). Decay LOW = motoren bremser nar PWM er 0.
const byte PWM_PIN = 7;
const byte PHASE_PIN = 6;
const byte DECAY_PIN = 5;
const byte MOTOR_PWM = 180;
const bool UP_PHASE_HIGH = true;  // Phase HIGH = opp

// Stepmotor for dora (DRV8813), halvsteg.
const byte ENABLE_A = 69;
const byte PHASE_A = 68;
const byte ENABLE_B = 67;
const byte PHASE_B = 66;
const int DOOR_OPEN_DIRECTION = 1;
const int DOOR_HALF_STEPS = 200;  // 200 halvsteg = helt apen

const byte LCD_BACKLIGHT = 4;

// Tider og grenser
const unsigned long MOVE_TIMEOUT_MS = 5000;  // Maks tid per etasje, ellers FEIL
const long WRONG_WAY_COUNTS = 200;           // Sa langt feil vei gir FEIL
const unsigned long SETTLE_MS = 100;         // Motoren ma sta stille sa lenge for dora apner
const long STILL_COUNTS = 2;                 // Tillatt stoy pa encoderen nar den star stille
const unsigned long DOOR_HOLD_MS = 4000;
const unsigned long STEP_INTERVAL_US = 2500;
const unsigned long DEBOUNCE_MS = 30;
const unsigned long MESSAGE_MS = 1000;       // "Ugyldig valg" vises i ca. 1 s

// Encoder: (forrige tilstand << 2 | ny tilstand) -> +1, -1 eller 0.
const int8_t transitionTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

// Halvstegtabell for dormotoren.
const byte enableA[8] = {1, 0, 1, 1, 1, 0, 1, 1};
const byte phaseA[8]  = {1, 1, 0, 0, 0, 1, 1, 1};
const byte enableB[8] = {1, 1, 1, 0, 1, 1, 1, 0};
const byte phaseB[8]  = {1, 1, 1, 1, 0, 0, 0, 1};

LiquidCrystal lcd(41, 40, 37, 36, 35, 34);

enum State {
  DECIDE,     // Velger neste handling
  MOVING,     // Kjorer en etasje
  STOPPING,   // Motor av, venter til encoderen star stille
  OPENING,
  DOOR_OPEN,
  CLOSING,
  FAULT       // Feil: star til reset
};

State state = DECIDE;

int currentFloor = 0;  // 0-4 internt
int direction = 1;     // Startretning OPP (UML v4: Init dir = UP)

bool bCab[FLOORS] = {};   // Heisknapper (inne i kupeen)
bool bUp[FLOORS] = {};    // Etasjeknapper OPP
bool bDown[FLOORS] = {};  // Etasjeknapper NED

bool rawPressed[FLOORS] = {};
bool stablePressed[FLOORS] = {};
unsigned long buttonChanged[FLOORS] = {};

volatile long motorCount = 0;  // Telles i interrupt
volatile byte previousEncoderState = 0;

long startCount = 0;   // Telling da kjoringen startet (feil vei-sjekk)
long targetCount = 0;  // Telling i neste etasje
long lastCount = 0;    // Forrige telling i STOPPING
bool openAfterStop = true;  // STOPPING: true = apne dora, false = snu (tilbake til DECIDE)

int doorPosition = 0;  // 0 = lukket, DOOR_HALF_STEPS = apen
int sequenceIndex = 0;

bool displayDirty = true;
bool invalidShown = false;
const char *faultText = "";

unsigned long travelStarted = 0;
unsigned long lastStillCheck = 0;
unsigned long doorOpened = 0;
unsigned long lastStep = 0;
unsigned long invalidAt = 0;

// ---------- MOTORENCODER ----------

// Kjorer ved hver flanke pa A eller B og teller +1/-1 via overgangstabellen.
void encoderInterrupt() {
  byte currentState = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  motorCount += transitionTable[(previousEncoderState << 2) | currentState];
  previousEncoderState = currentState;
}

// Leser motorCount trygt: long er 4 byte og kan endres midt i lesingen.
long readMotorCount() {
  long count;

  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    count = motorCount;
  }

  return ENCODER_SIGN * count;
}

// ---------- ANROP ----------

// Finnes det et anrop i etasjen?
bool requestAt(int floor) {
  return bCab[floor] || bUp[floor] || bDown[floor];
}

// Skal heisen stoppe her? Heisknapp, eller etasjeknapp i samme retning.
bool stopHere() {
  return bCab[currentFloor] ||
         (direction > 0 ? bUp[currentFloor] : bDown[currentFloor]);
}

// Finnes det anrop lenger fram i retning dir?
bool requestAhead(int dir) {
  for (int f = currentFloor + dir; f >= 0 && f < FLOORS; f += dir) {
    if (requestAt(f)) return true;
  }
  return false;
}

// Finnes det anrop i motsatt retning (her eller bak heisen)?
bool requestOpposite() {
  bool oppositeHere = direction > 0 ? bDown[currentFloor] : bUp[currentFloor];
  return oppositeHere || requestAhead(-direction);
}

// Sletter anropene som er betjent i denne etasjen (REQ 13).
void clearButtonsHere() {
  bCab[currentFloor] = false;

  if (direction > 0) {
    bUp[currentFloor] = false;
  } else {
    bDown[currentFloor] = false;
  }
}

// ---------- KNAPPER ----------

// Leser joysticken: 1 = opp, -1 = ned, 0 = midten.
int joystickDirection() {
  int yValue = analogRead(JOY_Y);

  if (yValue > JOY_HIGH) return JOYSTICK_UP_IS_HIGH ? 1 : -1;
  if (yValue < JOY_LOW) return JOYSTICK_UP_IS_HIGH ? -1 : 1;
  return 0;
}

// Debouncer knappene og registrerer et anrop ved hvert nytt trykk.
void readFloorButtons() {
  unsigned long now = millis();

  for (byte f = 0; f < FLOORS; ++f) {
    bool pressed = digitalRead(BUTTONS[f]) == HIGH;

    if (pressed != rawPressed[f]) {
      rawPressed[f] = pressed;
      buttonChanged[f] = now;
    }

    if (now - buttonChanged[f] >= DEBOUNCE_MS && pressed != stablePressed[f]) {
      stablePressed[f] = pressed;

      if (pressed) {
        // Joysticken leses bare nar en knapp faktisk trykkes.
        int selectedDirection = joystickDirection();

        if (selectedDirection == 0) {
          bCab[f] = true;                       // Heisknapp (REQ 11)
        } else if (selectedDirection > 0 && f < FLOORS - 1) {
          bUp[f] = true;                        // OPP-knapp (REQ 9)
        } else if (selectedDirection < 0 && f > 0) {
          bDown[f] = true;                      // NED-knapp (REQ 10)
        } else {
          invalidShown = true;                  // OPP i etg 5 / NED i etg 1
          invalidAt = now;
        }

        displayDirty = true;
      }
    }
  }
}

// ---------- MOTORER ----------

void setState(State next) {
  state = next;
  displayDirty = true;
}

// PWM 0 med decay LOW: motoren bremser.
void stopCabin() {
  analogWrite(PWM_PIN, 0);
}

void releaseDoor() {
  digitalWrite(ENABLE_A, LOW);
  digitalWrite(ENABLE_B, LOW);
}

// Stopper motoren og venter til encoderen star stille (SAF 8).
// openDoor = true: apne dora etterpa. false: heisen snur, tilbake til DECIDE.
void startStopping(bool openDoor) {
  stopCabin();
  openAfterStop = openDoor;
  lastCount = readMotorCount();
  lastStillCheck = millis();
  setState(STOPPING);
}

void startOpening() {
  lastStep = micros();
  setState(OPENING);
}

void startClosing() {
  lastStep = micros();
  setState(CLOSING);
}

// Starter kjoring en etasje i retning direction. Dora ma vaere lukket (SAF 8).
void startOneFloorMove() {
  if (doorPosition != 0) return;

  int nextFloor = currentFloor + direction;
  if (nextFloor < 0 || nextFloor >= FLOORS) return;  // REQ 5 og 6

  startCount = readMotorCount();
  targetCount = nextFloor * COUNTS_PER_FLOOR;  // Absolutt mal: feil hoper seg ikke opp

  digitalWrite(PHASE_PIN, (direction > 0) == UP_PHASE_HIGH ? HIGH : LOW);
  analogWrite(PWM_PIN, MOTOR_PWM);

  travelStarted = millis();
  setState(MOVING);
}

// Stopper motoren ved feil. Heisen star til den resettes.
void enterFault(const char *text) {
  stopCabin();
  faultText = text;
  setState(FAULT);
}

// Skriver ett halvsteg til dormotoren. Tabellen setter enable selv.
void writeDoorStep(int index) {
  digitalWrite(PHASE_A, phaseA[index]);
  digitalWrite(PHASE_B, phaseB[index]);
  digitalWrite(ENABLE_A, enableA[index]);
  digitalWrite(ENABLE_B, enableB[index]);
}

// Tar ett halvsteg hvert STEP_INTERVAL_US mens dora apner eller lukker.
void updateDoor() {
  if (state != OPENING && state != CLOSING) return;

  unsigned long now = micros();
  if (now - lastStep < STEP_INTERVAL_US) return;

  lastStep = now;

  int motion = state == OPENING ? 1 : -1;

  sequenceIndex = (sequenceIndex + motion * DOOR_OPEN_DIRECTION + 8) % 8;

  writeDoorStep(sequenceIndex);
  doorPosition += motion;

  if (state == OPENING && doorPosition >= DOOR_HALF_STEPS) {
    doorPosition = DOOR_HALF_STEPS;
    releaseDoor();

    clearButtonsHere();  // Forst nar dora er helt apen (REQ 13)
    doorOpened = millis();
    setState(DOOR_OPEN);
  } else if (state == CLOSING && doorPosition <= 0) {
    doorPosition = 0;
    releaseDoor();
    setState(DECIDE);
  }
}

// ---------- HEISLOGIKK ----------

// Tilstandsmaskinen. Kalles hver runde i loop(), blokkerer aldri.
void updateElevator() {
  unsigned long now = millis();

  switch (state) {
    case DECIDE:
      if (stopHere()) {
        startStopping(true);            // REQ 12 og 14
      } else if (requestAhead(direction)) {
        startOneFloorMove();
      } else if (requestOpposite()) {
        direction = -direction;         // REQ 16
        startStopping(false);           // Snu forst nar heisen star stille (UML)
      } else {
        stopCabin();                    // REQ 15
      }
      break;

    case MOVING: {
      long count = readMotorCount();
      bool arrived = direction > 0 ? count >= targetCount
                                   : count <= targetCount;
      bool wrongWay = direction > 0 ? count < startCount - WRONG_WAY_COUNTS
                                    : count > startCount + WRONG_WAY_COUNTS;

      if (arrived) {
        currentFloor += direction;
        setState(DECIDE);
      } else if (wrongWay) {
        enterFault("FEIL: feil vei");
      } else if (now - travelStarted >= MOVE_TIMEOUT_MS) {
        enterFault("FEIL: tidsfrist");
      }
      break;
    }

    case STOPPING:
      // Sammenlign tellingen hvert SETTLE_MS. Nesten uendret = star stille.
      if (now - lastStillCheck >= SETTLE_MS) {
        long count = readMotorCount();

        if (abs(count - lastCount) <= STILL_COUNTS) {
          if (openAfterStop) {
            startOpening();
          } else {
            setState(DECIDE);
          }
        }

        lastCount = count;
        lastStillCheck = now;
      }
      break;

    case DOOR_OPEN:
      if (now - doorOpened >= DOOR_HOLD_MS) {
        startClosing();
      }
      break;

    default:  // OPENING/CLOSING styres av updateDoor(). FAULT: star til reset.
      break;
  }

  updateDoor();
}

// ---------- LCD ----------

// Skriver en hel linje med mellomrom bak, sa den ikke ma viskes ut forst.
void printLine(byte row, const char *text) {
  lcd.setCursor(0, row);
  byte n = lcd.print(text);
  while (n++ < 16) lcd.write(' ');
}

// Dorens tilstand (REQ 7).
const char *doorText() {
  if (state == DOOR_OPEN) return "APEN";
  if (state == OPENING || state == CLOSING) return "HALV";
  return "LUKKET";
}

const char *statusText() {
  if (state == FAULT) return faultText;
  if (invalidShown) return "Ugyldig valg";

  switch (state) {
    case MOVING:    return direction > 0 ? "Kjorer OPP" : "Kjorer NED";
    case STOPPING:  return "Stopper";
    case OPENING:   return "Dor apner";
    case DOOR_OPEN: return direction > 0 ? "Dor APEN OPP" : "Dor APEN NED";
    case CLOSING:   return "Dor lukker";
    default:        return "Ledig";
  }
}

// Tegner LED og LCD bare nar noe er endret (displayDirty).
void updateDisplay() {
  if (invalidShown && millis() - invalidAt >= MESSAGE_MS) {
    invalidShown = false;
    displayDirty = true;
  }

  if (!displayDirty) return;
  displayDirty = false;

  for (byte f = 0; f < FLOORS; ++f) {
    digitalWrite(FLOOR_LEDS[f], f == currentFloor ? HIGH : LOW);
  }

  char line[17];
  snprintf(line, sizeof line, "Etg:%d Dor:%s", currentFloor + 1, doorText());
  printLine(0, line);
  printLine(1, statusText());
}

#if DEBUG
// Skriver telling og mal hvert 200 ms (se testplanen).
void debugPrint() {
  static unsigned long lastPrint = 0;

  if (millis() - lastPrint < 200) return;
  lastPrint = millis();

  Serial.print(readMotorCount());
  Serial.print(' ');
  Serial.println(targetCount);
}
#endif

// ---------- OPPSTART ----------

void setup() {
#if DEBUG
  Serial.begin(9600);
#endif

  // DC-motor av. Decay LOW: bremser ved PWM 0.
  pinMode(PWM_PIN, OUTPUT);
  pinMode(PHASE_PIN, OUTPUT);
  pinMode(DECAY_PIN, OUTPUT);
  stopCabin();
  digitalWrite(DECAY_PIN, LOW);

  // Dormotor: spolene av til forste steg.
  pinMode(ENABLE_A, OUTPUT);
  pinMode(PHASE_A, OUTPUT);
  pinMode(ENABLE_B, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  releaseDoor();

  dac_init();
  set_dac(4095, 4095);  // 1 A per fase i dormotoren

  for (byte f = 0; f < FLOORS; ++f) {
    pinMode(FLOOR_LEDS[f], OUTPUT);
    pinMode(BUTTONS[f], INPUT);  // Pull-down og debounce sitter pa kortet
  }

  // Motorencoder. motorCount = 0 her betyr etasje 1.
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  previousEncoderState =
      (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  attachInterrupt(digitalPinToInterrupt(ENCODER_A), encoderInterrupt, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_B), encoderInterrupt, CHANGE);

  pinMode(LCD_BACKLIGHT, OUTPUT);
  digitalWrite(LCD_BACKLIGHT, HIGH);
  lcd.begin(16, 2);
}

void loop() {
  readFloorButtons();
  updateElevator();
  updateDisplay();
#if DEBUG
  debugPrint();
#endif
}
