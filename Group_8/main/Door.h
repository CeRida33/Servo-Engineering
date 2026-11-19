#pragma once
#include <Arduino.h>

// Door stepper (DRV8813), half-step.
const byte ENABLE_A = 69;
const byte PHASE_A = 68;
const byte ENABLE_B = 67;
const byte PHASE_B = 66;
const int DOOR_OPEN_DIRECTION = 1;
const int DOOR_HALF_STEPS = 200;              // Fully open
const int DOOR_RAMP_STEPS = 50;               // Door slows down over this many steps at each end
const unsigned long STEP_INTERVAL_US = 2500;  // Time per half-step at full speed

// Opens and closes the door. open()/close() only set the goal,
// update() takes one step at a time so the program never blocks.
class Door {
  public:
    void begin();               // Call once in setup()
    void open();
    void close();
    void update();              // Call every loop
    bool isOpen();
    bool isClosed();
    int position();             // 0 = closed, DOOR_HALF_STEPS = open

  private:
    void writeStep(int index);
    void release();             // Motor current off

    int pos = 0;                // Was doorPosition
    int target = 0;             // Where the door is going
    int sequenceIndex = 0;      // Place in the half-step table
    unsigned long lastStep = 0;
};
