#include <LiquidCrystal.h>
#include "dac.h"
#include <util/atomic.h>

// E
// Heis med 5 etasjer pa All in One Servo Lab (Arduino Mega 2560).
// DC-motoren er heisen. Posisjonen males med motorencoderen:
// en etasje = en runde pa svinghjulet. Stepmotoren er dora.
// Oppstart: kupeen star i etasje 1 med lukket dor. Det finnes ingen
// etasjesensor, sa motorCount = 0 ved oppstart betyr etasje 1.

#define DEBUG 0  // 1 = skriv motorCount til Serial (9600) for kalibrering

// Pins and constants
const byte FLOORS = 7;
const byte BUTTONS[FLOORS] = {23, 24, 25, 26, 27, 28, 29};     // Etasje 1-5
const byte FLOOR_LEDS[FLOORS] = {48, 47, 46, 45, 44, 43, 42};  // Lyser i etasjen heisen er i

// Joystick Y velgerchoose UP or DOWN outside the cabin in each floor.
const byte JOY_Y = A2;
const bool JOYSTICK_UP_IS_HIGH = true;
const int JOY_LOW = 350;
const int JOY_HIGH = 674;

// Motorencoder has 16 poles, gir 131:1, pa interruptpin 20 and 21.
const byte ENCODER_A = 20;
const byte ENCODER_B = 21;
const int ENCODER_SIGN = -1;  // Set to -1 counter goes wrong way
// All flanks count 64 and ratio of 131 make count = 8384 (one floor)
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
  MOVING,     // Moving one floor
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



// ---------- Startup ----------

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
