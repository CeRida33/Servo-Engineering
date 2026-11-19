#pragma once          // inclueds once
#include <Arduino.h>  

// Logs events and positions over Serial as CSV "t_ms,kind,value" for elevator_log.m.
// kind: F = reached floor, U = hall call up, D = hall call down,
//       C = cabin request (value = floor 1-7),
//       P = cabin position (encoder count), O = door position (0 closed ... 200 open).
class Logger {
public:                                        // + in UML: used from outside
  void begin();                                // Call once in setup()
  void event(char kind, long value);           // Log one event right now
  void position(long cabinCount, int doorPos); // Call every loop, logs at 50 Hz

private:                                       // - in UML: only Logger uses these
  static const unsigned long INTERVAL_MS = 20; // Position sample rate: 50 Hz
  unsigned long lastLog = 0;                   // Time of the last position log
};
