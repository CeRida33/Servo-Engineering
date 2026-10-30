// ---------- Door-MOTOR ----------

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

// Stopper motoren. Dora apnes forst nar encoderen star stille (SAF 8).
void startStopping() {
  stopCabin();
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
