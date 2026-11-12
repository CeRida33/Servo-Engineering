#include "Door.h"
#include "dac.h"

// Door half-step table.
static const byte enableA[8] = {1, 0, 1, 1, 1, 0, 1, 1};
static const byte phaseA[8]  = {1, 1, 0, 0, 0, 1, 1, 1};
static const byte enableB[8] = {1, 1, 1, 0, 1, 1, 1, 0};
static const byte phaseB[8]  = {1, 1, 1, 1, 0, 0, 0, 1};

void Door::begin() {
  pinMode(ENABLE_A, OUTPUT);
  pinMode(PHASE_A, OUTPUT);
  pinMode(ENABLE_B, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  release();

  dac_init();
  set_dac(4095, 4095);  // 1 A per door phase
}

void Door::open() {
  target = DOOR_HALF_STEPS;
  lastStep = micros();
}

void Door::close() {
  target = 0;
  lastStep = micros();
}

bool Door::isOpen()   { return pos >= DOOR_HALF_STEPS; }
bool Door::isClosed() { return pos <= 0; }
int  Door::position() { return pos; }

void Door::release() {
  digitalWrite(ENABLE_A, LOW);
  digitalWrite(ENABLE_B, LOW);
}

void Door::writeStep(int index) {
  digitalWrite(PHASE_A, phaseA[index]);
  digitalWrite(PHASE_B, phaseB[index]);
  digitalWrite(ENABLE_A, enableA[index]);
  digitalWrite(ENABLE_B, enableB[index]);
}

// One half-step per interval until the door reaches its target.
// Soft start/stop: up to 3x slower steps near both ends.
void Door::update() {
  if (pos == target) return;

  int fromEnd = min(pos, DOOR_HALF_STEPS - pos);
  unsigned long interval = STEP_INTERVAL_US;
  if (fromEnd < DOOR_RAMP_STEPS) {
    interval += 2 * STEP_INTERVAL_US * (DOOR_RAMP_STEPS - fromEnd) / DOOR_RAMP_STEPS;
  }

  unsigned long now = micros();
  if (now - lastStep < interval) return;
  lastStep = now;

  int motion = target > pos ? 1 : -1;  // 1 = opening, -1 = closing

  sequenceIndex = (sequenceIndex + motion * DOOR_OPEN_DIRECTION + 8) % 8;
  writeStep(sequenceIndex);
  pos += motion;

  if (pos == target) release();  // Fully open or fully closed
}
