#pragma once
#include <Arduino.h>

// DC motor (DRV8840). Decay LOW = brake at PWM 0.
const byte PWM_PIN = 7;
const byte PHASE_PIN = 6;
const byte DECAY_PIN = 5;
const byte MOTOR_PWM = 180;     // Full speed
const byte MIN_PWM = 60;        // Slowest speed that still turns the motor
const long RAMP_COUNTS = 2500;  // Speed-up / slow-down distance (~30 % of a floor)
const bool UP_PHASE_HIGH = true;

// Drives the cabin motor with a speed ramp.
class Cabin {
  public:
    void begin();                    // Call once in setup()
    void drive(int dir, long count); // Start (from rest) or keep going in dir
    void stop();                     // PWM 0 with decay LOW brakes the motor
    // Speed ramp: up over RAMP_COUNTS from rest,
    // down over RAMP_COUNTS before target if slowDown is true.
    void updateSpeed(long count, long target, bool slowDown);

  private:
    byte pwm = 0;        // Current motor PWM, 0 = stopped (was cabinPwm)
    long rampStart = 0;  // Count where the cabin started from rest
};
