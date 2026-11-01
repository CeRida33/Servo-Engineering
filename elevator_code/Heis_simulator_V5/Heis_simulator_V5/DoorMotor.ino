// ---------- Motors ----------

void setState(State next) {
  state = next;
  displayDirty = true;
}

// PWM 0 with decay LOW brakes the motor.
void stopCabin() {
  cabinPwm = 0;
  analogWrite(PWM_PIN, 0);
}

void releaseDoor() {
  digitalWrite(ENABLE_A, LOW);
  digitalWrite(ENABLE_B, LOW);
}

// Motor off; the door opens only at standstill (SAF 8).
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

// Moves one floor in the current direction. Door must be closed (SAF 8).
void startOneFloorMove() {
  if (doorPosition != 0) return;

  int nextFloor = currentFloor + direction;
  if (nextFloor < 0 || nextFloor >= FLOORS) return;  // REQ 5 and 6

  startCount = readMotorCount();
  targetCount = nextFloor * COUNTS_PER_FLOOR;  // Absolute target, no drift

  // From rest: start slow and ramp up. Passing a floor: keep the speed.
  if (cabinPwm == 0) {
    rampStartCount = startCount;
    cabinPwm = MIN_PWM;
  }

  digitalWrite(PHASE_PIN, (direction > 0) == UP_PHASE_HIGH ? HIGH : LOW);
  analogWrite(PWM_PIN, cabinPwm);

  travelStarted = millis();
  setState(MOVING);
}

// Speed ramp: up over RAMP_COUNTS from rest, down over RAMP_COUNTS before a stop.
void updateCabinSpeed(long count) {
  long ramp = min(abs(count - rampStartCount), RAMP_COUNTS);

  if (stopsAtNextFloor()) {
    ramp = min(ramp, abs(targetCount - count));
  }

  cabinPwm = MIN_PWM + (MOTOR_PWM - MIN_PWM) * ramp / RAMP_COUNTS;
  analogWrite(PWM_PIN, cabinPwm);
}

// Stops the motor; stays in FAULT until reset.
void enterFault(const char *text) {
  stopCabin();
  faultText = text;
  setState(FAULT);
}

void writeDoorStep(int index) {
  digitalWrite(PHASE_A, phaseA[index]);
  digitalWrite(PHASE_B, phaseB[index]);
  digitalWrite(ENABLE_A, enableA[index]);
  digitalWrite(ENABLE_B, enableB[index]);
}

// One half-step per interval while opening or closing.
// Soft start/stop: up to 3x slower steps near both ends.
void updateDoor() {
  if (state != OPENING && state != CLOSING) return;

  int fromEnd = min(doorPosition, DOOR_HALF_STEPS - doorPosition);
  unsigned long interval = STEP_INTERVAL_US;
  if (fromEnd < DOOR_RAMP_STEPS) {
    interval += 2 * STEP_INTERVAL_US * (DOOR_RAMP_STEPS - fromEnd) / DOOR_RAMP_STEPS;
  }

  unsigned long now = micros();
  if (now - lastStep < interval) return;

  lastStep = now;

  int motion = state == OPENING ? 1 : -1;

  sequenceIndex = (sequenceIndex + motion * DOOR_OPEN_DIRECTION + 8) % 8;

  writeDoorStep(sequenceIndex);
  doorPosition += motion;

  if (state == OPENING && doorPosition >= DOOR_HALF_STEPS) {
    doorPosition = DOOR_HALF_STEPS;
    releaseDoor();

    clearButtonsHere();  // Only when fully open (REQ 13)
    doorOpened = millis();
    setState(DOOR_OPEN);
  } else if (state == CLOSING && doorPosition <= 0) {
    doorPosition = 0;
    releaseDoor();
    setState(DECIDE);
  }
}
