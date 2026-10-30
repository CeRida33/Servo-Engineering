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