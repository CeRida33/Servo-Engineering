#pragma once
#include <Arduino.h>
#include "Buttons.h"
#include "Cabin.h"
#include "Door.h"
#include "Encoder.h"

const long COUNTS_PER_FLOOR = 8384;          // 64 counts/rev x 131 (gear ratio)
const unsigned long MOVE_TIMEOUT_MS = 5000;  // Max time per floor
const long WRONG_WAY_COUNTS = 200;           // Wrong-way limit
const unsigned long SETTLE_MS = 100;         // Standstill time before door opens
const long STILL_COUNTS = 2;                 // Encoder noise allowed at standstill
const unsigned long DOOR_HOLD_MS = 4000;     // Door open time

enum State {
  DECIDE,
  MOVING,
  STOPPING,  // Motor off, waiting for standstill
  OPENING,
  DOOR_OPEN,
  CLOSING,
  FAULT
};

// The state machine (the activity diagram). Uses the other parts,
// which are created in the main file and passed in.
class Elevator {
  public:
    Elevator(Cabin& cabin, Door& door, Buttons& buttons, Encoder& encoder);
    void update();                // Call every loop. Never blocks.

    // Read-only access for Display
    State getState()            { return state; }
    int getFloor()              { return currentFloor; }  // 0-6
    int getDirection()          { return direction; }     // 1 = up, -1 = down
    const char *getFaultText()  { return faultText; }

  private:
    void startStopping();
    void startOneFloorMove();
    void enterFault(const char *text);

    // The parts the elevator has (& = the same object as in the main file)
    Cabin& cabin;
    Door& door;
    Buttons& buttons;
    Encoder& encoder;

    State state = DECIDE;
    int currentFloor = 0;         // 0-6
    int direction = 1;            // Start UP
    const char *faultText = "";

    long startCount = 0;          // Count at start of move
    long targetCount = 0;         // Count at next floor
    long lastCount = 0;           // Last count in STOPPING
    unsigned long travelStarted = 0;
    unsigned long lastStillCheck = 0;
    unsigned long doorOpened = 0;
};
