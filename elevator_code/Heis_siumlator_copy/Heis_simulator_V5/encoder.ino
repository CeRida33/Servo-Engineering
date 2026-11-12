// ---------- Motor encoder ----------

// Runs on every edge of A or B.
void encoderInterrupt() {
  byte currentState = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  motorCount += transitionTable[(previousEncoderState << 2) | currentState];
  previousEncoderState = currentState;
}

// Atomic read: motorCount is 4 bytes and changes in the interrupt.
long readMotorCount() {
  long count;

  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    count = motorCount;
  }

  return ENCODER_SIGN * count;
}
