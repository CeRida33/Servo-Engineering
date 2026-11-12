#include <LiquidCrystal.h>
#include "dac.h"
#include <util/atomic.h>

// DC motor = cabin, position from the motor encoder (1 floor = 1 flywheel turn).
// Stepper motor = door. Start at floor 1, door closed.

#define DEBUG 0  // 1 = also print motorCount (mixes with the event log)

// ---------- Pins and constants ----------

const byte FLOORS = 7;
const byte BUTTONS[FLOORS] = {23, 24, 25, 26, 27, 28, 29};     // Floor Button 1-7
const byte FLOOR_LEDS[FLOORS] = {48, 47, 46, 45, 44, 43, 42};  // Floot Light 1-7

// Joystick Y up/down for every floor
const byte JOY_Y = A2;
const bool JOYSTICK_UP_IS_HIGH = true;
const int JOY_LOW = 350;
const int JOY_HIGH = 674;

// Motor encoder: 16 poles, gear 131:1, interrupt pins 20 and 21.
const byte ENCODER_A = 20;
const byte ENCODER_B = 21;
const int ENCODER_SIGN = -1;         // Flips count direction
const long COUNTS_PER_FLOOR = 8384;  // 64 counts/rev x 131(ratio)

// DC motor (DRV8840). Decay LOW = brake at PWM 0.
const byte PWM_PIN = 7;
const byte PHASE_PIN = 6;
const byte DECAY_PIN = 5;
const byte MOTOR_PWM = 180;       // Full speed
const byte MIN_PWM = 60;          // Slowest speed that still turns the motor
const long RAMP_COUNTS = 2500;    // Speed-up / slow-down distance (~30 % of a floor)
const bool UP_PHASE_HIGH = true;

// Door stepper (DRV8813), half-step.
const byte ENABLE_A = 69;
const byte PHASE_A = 68;
const byte ENABLE_B = 67;
const byte PHASE_B = 66;
const int DOOR_OPEN_DIRECTION = 1;
const int DOOR_HALF_STEPS = 200;  // Fully open
const int DOOR_RAMP_STEPS = 50;   // Door slows down over this many steps at each end

const byte LCD_BACKLIGHT = 4;

// Timing and limits
const unsigned long MOVE_TIMEOUT_MS = 5000;  // Max time per floor
const long WRONG_WAY_COUNTS = 200;           // Wrong-way limit
const unsigned long SETTLE_MS = 100;         // Standstill time before door opens
const long STILL_COUNTS = 2;                 // Encoder noise allowed at standstill
const unsigned long DOOR_HOLD_MS = 4000;
const unsigned long STEP_INTERVAL_US = 2500;
const unsigned long DEBOUNCE_MS = 30;
const unsigned long MESSAGE_MS = 1000;       // "Invalid choice" display time

// Encoder: (old state << 2 | new state) -> +1, -1 or 0.
const int8_t transitionTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

// Door half-step table.
const byte enableA[8] = {1, 0, 1, 1, 1, 0, 1, 1};
const byte phaseA[8]  = {1, 1, 0, 0, 0, 1, 1, 1};
const byte enableB[8] = {1, 1, 1, 0, 1, 1, 1, 0};
const byte phaseB[8]  = {1, 1, 1, 1, 0, 0, 0, 1};

LiquidCrystal lcd(41, 40, 37, 36, 35, 34);

enum State {
  DECIDE,
  MOVING,
  STOPPING,  // Motor off, waiting for standstill
  OPENING,
  DOOR_OPEN,
  CLOSING,
  FAULT      
};

State state = DECIDE;

int currentFloor = 0;  // 0-6
int direction = 1;     // Start UP

bool bCab[FLOORS] = {};   // Cab calls
bool bUp[FLOORS] = {};    // Hall calls UP
bool bDown[FLOORS] = {};  // Hall calls DOWN

bool rawPressed[FLOORS] = {};
bool stablePressed[FLOORS] = {};
unsigned long buttonChanged[FLOORS] = {};

volatile long motorCount = 0;
volatile byte previousEncoderState = 0;

long startCount = 0;   // Count at start of move
long targetCount = 0;  // Count at next floor
long lastCount = 0;    // Last count in STOPPING
long rampStartCount = 0;  // Count where the cabin started from rest
byte cabinPwm = 0;        // Current motor PWM, 0 = stopped

int doorPosition = 0;  // 0 = closed, DOOR_HALF_STEPS = open
int sequenceIndex = 0;

bool displayDirty = true;
bool invalidShown = false;
const char *faultText = "";

unsigned long travelStarted = 0;
unsigned long lastStillCheck = 0;
unsigned long doorOpened = 0;
unsigned long lastStep = 0;
unsigned long invalidAt = 0;

// ---------- Setup and loop ----------

void setup() {
  // Event log for MATLAB (Plotting.ino)
  Serial.begin(115200);
  Serial.println("t_ms,kind,value");
  logEvent('F', 1);

  // DC motor off
  pinMode(PWM_PIN, OUTPUT);
  pinMode(PHASE_PIN, OUTPUT);
  pinMode(DECAY_PIN, OUTPUT);
  stopCabin();
  digitalWrite(DECAY_PIN, LOW);

  // Door motor off
  pinMode(ENABLE_A, OUTPUT);
  pinMode(PHASE_A, OUTPUT);
  pinMode(ENABLE_B, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  releaseDoor();

  dac_init();
  set_dac(4095, 4095);  // 1 A per door phase

  for (byte f = 0; f < FLOORS; ++f) {
    pinMode(FLOOR_LEDS[f], OUTPUT);
    pinMode(BUTTONS[f], INPUT);
  }

  // Encoder: motorCount = 0 is floor 1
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
  logPosition();
#if DEBUG
  debugPrint();
#endif
}
