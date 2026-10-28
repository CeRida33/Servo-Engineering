#include <LiquidCrystal.h>
#include <dac.h>
#include <util/atomic.h>

// Tidsbasert simulering uten etasje- eller dorsensorer.
// Start fysisk i etasje 1 med lukket dor.

const byte FLOORS = 5;
const byte BUTTONS[FLOORS] = {29, 28, 27, 26, 25};
const byte FLOOR_LEDS[FLOORS] = {42, 43, 44, 45, 46};

const byte JOY_X = A1;
const byte JOY_Y = A2;
const bool JOYSTICK_UP_IS_HIGH = true;
const int JOY_LOW = 350;
const int JOY_HIGH = 674;

// Frontpanelets encoder: brukes til etasjevalg.
const byte ENCODER_A = 18;
const byte ENCODER_B = 19;
const byte ENCODER_BUTTON = 2;
const byte COUNTS_PER_FLOOR = 4;

const byte PWM_PIN = 7;
const byte PHASE_PIN = 6;
const byte DECAY_PIN = 5;

const byte ENABLE_A = 69;
const byte PHASE_A = 68;
const byte ENABLE_B = 67;
const byte PHASE_B = 66;

const byte MOTOR_PWM = 180;
const bool UP_PHASE_HIGH = true;
const int DOOR_OPEN_DIRECTION = 1;

const unsigned long FLOOR_TRAVEL_MS = 2000;
const unsigned long DOOR_HOLD_MS = 4000;
const unsigned long STEP_INTERVAL_US = 2500;
const unsigned long DEBOUNCE_MS = 30;
const int DOOR_HALF_STEPS = 200;

LiquidCrystal lcd(41, 40, 37, 36, 35, 34);

enum State {
  DECIDE,
  MOVING,
  OPENING,
  DOOR_OPEN,
  CLOSING
};

State state = DECIDE;

int currentFloor = 0;  // 0-4 internt
int direction = -1;    // Startretning NED
byte selectedFloor = 1; // 1-5

bool bCab[FLOORS] = {};
bool bUp[FLOORS] = {};
bool bDown[FLOORS] = {};

bool rawPressed[FLOORS] = {};
bool stablePressed[FLOORS] = {};
unsigned long buttonChanged[FLOORS] = {};

// Encoder
volatile long encoderCount = 0;
volatile byte previousEncoderState = 0;

long previousCount = 0;
long partialCount = 0;

const int8_t transitionTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

bool lastConfirmReading = false;
bool stableConfirmPressed = false;
unsigned long confirmChanged = 0;

int xValue = 512;
int yValue = 512;
int doorPosition = 0;
int sequenceIndex = 0;

bool motorRunning = false;
bool displayDirty = true;

unsigned long travelStarted = 0;
unsigned long doorOpened = 0;
unsigned long lastStep = 0;
unsigned long lastDisplay = 0;

// ---------- ENCODER ----------

void encoderInterrupt() {
  byte currentState =
      (digitalRead(ENCODER_A) << 1) |
       digitalRead(ENCODER_B);

  byte transition =
      (previousEncoderState << 2) | currentState;

  encoderCount += transitionTable[transition];
  previousEncoderState = currentState;
}

void readEncoderSelection() {
  long count;

  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    count = encoderCount;
  }

  partialCount += count - previousCount;
  previousCount = count;

  byte oldFloor = selectedFloor;

  while (partialCount >= COUNTS_PER_FLOOR) {
    partialCount -= COUNTS_PER_FLOOR;

    if (selectedFloor < FLOORS) {
      selectedFloor++;
    }
  }

  while (partialCount <= -(long)COUNTS_PER_FLOOR) {
    partialCount += COUNTS_PER_FLOOR;

    if (selectedFloor > 1) {
      selectedFloor--;
    }
  }

  if (selectedFloor != oldFloor) {
    displayDirty = true;
  }
}

void readEncoderConfirm() {
  unsigned long now = millis();
  bool pressed = digitalRead(ENCODER_BUTTON) == HIGH;

  if (pressed != lastConfirmReading) {
    lastConfirmReading = pressed;
    confirmChanged = now;
  }

  if (now - confirmChanged >= DEBOUNCE_MS &&
      pressed != stableConfirmPressed) {
    stableConfirmPressed = pressed;

    if (pressed) {
      // Bekreft valgt etasje som et kupevalg.
      bCab[selectedFloor - 1] = true;
      displayDirty = true;
    }
  }
}

// ---------- ANROP ----------

bool requestAt(int floor) {
  return bCab[floor] || bUp[floor] || bDown[floor];
}

bool stopHere() {
  return bCab[currentFloor] ||
         (direction > 0
              ? bUp[currentFloor]
              : bDown[currentFloor]);
}

bool requestAhead(int dir) {
  for (int f = currentFloor + dir;
       f >= 0 && f < FLOORS;
       f += dir) {
    if (requestAt(f)) return true;
  }
  return false;
}

bool requestOpposite() {
  bool oppositeHere = direction > 0
                          ? bDown[currentFloor]
                          : bUp[currentFloor];

  return oppositeHere || requestAhead(-direction);
}

void clearButtonsHere() {
  bCab[currentFloor] = false;

  if (direction > 0) {
    bUp[currentFloor] = false;
  } else {
    bDown[currentFloor] = false;
  }
}

int joystickDirection() {
  if (yValue > JOY_HIGH) {
    return JOYSTICK_UP_IS_HIGH ? 1 : -1;
  }

  if (yValue < JOY_LOW) {
    return JOYSTICK_UP_IS_HIGH ? -1 : 1;
  }

  return 0;
}

void readFloorButtons() {
  xValue = analogRead(JOY_X);
  yValue = analogRead(JOY_Y);

  unsigned long now = millis();

  for (byte f = 0; f < FLOORS; ++f) {
    bool pressed = digitalRead(BUTTONS[f]) == HIGH;

    if (pressed != rawPressed[f]) {
      rawPressed[f] = pressed;
      buttonChanged[f] = now;
    }

    if (now - buttonChanged[f] >= DEBOUNCE_MS &&
        pressed != stablePressed[f]) {
      stablePressed[f] = pressed;

      if (pressed) {
        int selectedDirection = joystickDirection();

        if (selectedDirection == 0) {
          bCab[f] = true;
        } else if (selectedDirection > 0 && f < FLOORS - 1) {
          bUp[f] = true;
        } else if (selectedDirection < 0 && f > 0) {
          bDown[f] = true;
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

void stopCabin() {
  analogWrite(PWM_PIN, 0);
  motorRunning = false;
}

void releaseDoor() {
  digitalWrite(ENABLE_A, LOW);
  digitalWrite(ENABLE_B, LOW);
}

void startOpening() {
  stopCabin();
  lastStep = micros();
  setState(OPENING);
}

void startClosing() {
  lastStep = micros();
  setState(CLOSING);
}

void startOneFloorMove() {
  if (doorPosition != 0) return;

  int nextFloor = currentFloor + direction;
  if (nextFloor < 0 || nextFloor >= FLOORS) return;

  digitalWrite(
      PHASE_PIN,
      (direction > 0) == UP_PHASE_HIGH ? HIGH : LOW
  );

  digitalWrite(DECAY_PIN, LOW);
  analogWrite(PWM_PIN, MOTOR_PWM);

  motorRunning = true;
  travelStarted = millis();
  setState(MOVING);
}

void writeDoorStep(int index) {
  const byte enableA[8] = {1, 0, 1, 1, 1, 0, 1, 1};
  const byte phaseA[8]  = {1, 1, 0, 0, 0, 1, 1, 1};
  const byte enableB[8] = {1, 1, 1, 0, 1, 1, 1, 0};
  const byte phaseB[8]  = {1, 1, 1, 1, 0, 0, 0, 1};

  releaseDoor();

  digitalWrite(PHASE_A, phaseA[index]);
  digitalWrite(PHASE_B, phaseB[index]);
  digitalWrite(ENABLE_A, enableA[index]);
  digitalWrite(ENABLE_B, enableB[index]);
}

void updateDoor() {
  if (state != OPENING && state != CLOSING) return;

  unsigned long now = micros();
  if (now - lastStep < STEP_INTERVAL_US) return;

  lastStep = now;

  int motion = state == OPENING ? 1 : -1;

  sequenceIndex =
      (sequenceIndex + motion * DOOR_OPEN_DIRECTION + 8) % 8;

  writeDoorStep(sequenceIndex);
  doorPosition += motion;

  if (state == OPENING &&
      doorPosition >= DOOR_HALF_STEPS) {
    doorPosition = DOOR_HALF_STEPS;
    releaseDoor();

    clearButtonsHere();
    doorOpened = millis();
    setState(DOOR_OPEN);
  } else if (state == CLOSING && doorPosition <= 0) {
    doorPosition = 0;
    releaseDoor();
    setState(DECIDE);
  }
}

// ---------- HEISLOGIKK ----------

void updateElevator() {
  unsigned long now = millis();

  switch (state) {
    case DECIDE:
      if (stopHere()) {
        startOpening();
      } else if (requestAhead(direction)) {
        startOneFloorMove();
      } else if (requestOpposite()) {
        stopCabin();
        direction = -direction;
        displayDirty = true;
      } else {
        stopCabin();
      }
      break;

    case MOVING:
      if (now - travelStarted >= FLOOR_TRAVEL_MS) {
        currentFloor += direction;
        setState(DECIDE);
      }
      break;

    case OPENING:
      break;

    case DOOR_OPEN:
      if (now - doorOpened >= DOOR_HOLD_MS) {
        startClosing();
      }
      break;

    case CLOSING:
      break;
  }

  updateDoor();
}

// ---------- LCD OG SERIAL ----------

void updateDisplay() {
  unsigned long now = millis();

  if (!displayDirty && now - lastDisplay < 250) return;

  displayDirty = false;
  lastDisplay = now;

  for (byte f = 0; f < FLOORS; ++f) {
    digitalWrite(
        FLOOR_LEDS[f],
        f == currentFloor ? HIGH : LOW
    );
  }

  // Linje 1: heisens etasje og encoderens valg.
  lcd.setCursor(0, 0);
  lcd.print("                ");
  lcd.setCursor(0, 0);

  lcd.print("Etg:");
  lcd.print(currentFloor + 1);
  lcd.print(" Velg:");
  lcd.print(selectedFloor);

  // Stjerne betyr at dette kupevalget venter i koen.
  lcd.print(bCab[selectedFloor - 1] ? "*" : " ");

  lcd.setCursor(0, 1);
  lcd.print("                ");
  lcd.setCursor(0, 1);

  if (state == OPENING) {
    lcd.print("Dor apner");
  } else if (state == CLOSING) {
    lcd.print("Dor lukker");
  } else if (state == DOOR_OPEN) {
    lcd.print(direction > 0 ? "Dor APEN OPP" : "Dor APEN NED");
  } else if (motorRunning) {
    lcd.print(direction > 0 ? "Kjorer OPP" : "Kjorer NED");
  } else {
    lcd.print("Trykk = bekreft");
  }
}

void monitorJoystick() {
  static unsigned long lastPrint = 0;
  unsigned long now = millis();

  if (now - lastPrint < 200) return;
  if (Serial.availableForWrite() < 40) return;

  lastPrint = now;

  Serial.print("X-verdi = ");
  Serial.print(xValue);
  Serial.print(" Y-verdi = ");
  Serial.println(yValue);
}

// ---------- OPPSTART ----------

void setup() {
  Serial.begin(9600);

  pinMode(PWM_PIN, OUTPUT);
  stopCabin();

  pinMode(PHASE_PIN, OUTPUT);
  pinMode(DECAY_PIN, OUTPUT);
  digitalWrite(DECAY_PIN, LOW);

  pinMode(ENABLE_A, OUTPUT);
  pinMode(ENABLE_B, OUTPUT);
  releaseDoor();

  pinMode(PHASE_A, OUTPUT);
  pinMode(PHASE_B, OUTPUT);

  dac_init();
  set_dac(4095, 4095);

  for (byte f = 0; f < FLOORS; ++f) {
    pinMode(FLOOR_LEDS[f], OUTPUT);
    pinMode(BUTTONS[f], INPUT);

    rawPressed[f] = stablePressed[f] =
        digitalRead(BUTTONS[f]) == HIGH;

    buttonChanged[f] = millis();
  }

  pinMode(ENCODER_A, INPUT);
  pinMode(ENCODER_B, INPUT);
  pinMode(ENCODER_BUTTON, INPUT);

  previousEncoderState =
      (digitalRead(ENCODER_A) << 1) |
       digitalRead(ENCODER_B);

  lastConfirmReading = stableConfirmPressed =
      digitalRead(ENCODER_BUTTON) == HIGH;

  confirmChanged = millis();

  attachInterrupt(
      digitalPinToInterrupt(ENCODER_A),
      encoderInterrupt,
      CHANGE
  );

  attachInterrupt(
      digitalPinToInterrupt(ENCODER_B),
      encoderInterrupt,
      CHANGE
  );

  pinMode(4, OUTPUT);
  analogWrite(4, 255);

  lcd.begin(16, 2);
  updateDisplay();
}

void loop() {
  readEncoderSelection();
  readEncoderConfirm();
  readFloorButtons();
  updateElevator();
  updateDisplay();
  monitorJoystick();
}