#include "Encoder.h"
#include <util/atomic.h>

// static variables are created once here
volatile long Encoder::count = 0;
volatile byte Encoder::previous = 0;

// (old state << 2 | new state) -> +1, -1 or 0.
static const int8_t transitionTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

void Encoder::begin() {
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  previous = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  attachInterrupt(digitalPinToInterrupt(ENCODER_A), interrupt, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_B), interrupt, CHANGE);
}

void Encoder::interrupt() {
  byte current = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  count += transitionTable[(previous << 2) | current];
  previous = current;
}

// Atomic read: count is 4 bytes and changes in the interrupt.
long Encoder::read() {
  long value;

  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    value = count;
  }

  return ENCODER_SIGN * value;
}
