#pragma once
#include <Arduino.h>

// Motor encoder: 16 poles, gear 131:1, interrupt pins 20 and 21.
const byte ENCODER_A = 20;
const byte ENCODER_B = 21;
const int ENCODER_SIGN = -1;  // Flips count direction

// Counts encoder edges in an interrupt. Count 0 = floor 1.
class Encoder {
  public:
    void begin();  // Call once in setup()
    long read();   // Cabin position in counts (was readMotorCount())

  private:
    // static: attachInterrupt() can only call a function that belongs to the
    // class, not to one object. Its variables must then be static too.
    static void interrupt();          // Runs on every edge of A or B
    static volatile long count;       // Changed in the interrupt
    static volatile byte previous;    // Last A/B state
};
