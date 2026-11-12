#pragma once
#include <Arduino.h>

const byte FLOORS = 7;
const byte BUTTONS[FLOORS] = {23, 24, 25, 26, 27, 28, 29};     // Floor Button 1-7

const byte JOY_Y = A2; // Joystick Y up/down for every floor

// constant value for up and down potentiometer values
const bool JOYSTICK_UP_IS_HIGH = true;
const int JOY_LOW = 350;
const int JOY_HIGH = 674;

// used for button=true when pushed at least 30 ms
const unsigned long DEBOUNCE_MS = 30;

// Reads the floor buttons + joystick and keeps track of all requests.
// floor and dir come from the elevator.
class Buttons {
  public:
    void begin();                              // Call once in setup()
    bool read();                               // Call every loop. true = invalid press
    bool stopHere(int floor, int dir);         // Request here in our direction?
    bool requestAhead(int floor, int dir);     // Any request further in dir?
    bool requestOpposite(int floor, int dir);  // Request here or behind?
    bool stopsAtNextFloor(int floor, int dir); // Used to slow down in time
    void clearHere(int floor, int dir);        // Clear served requests

  private:
    int joystickDirection();                   // 1 = up, -1 = down, 0 = centre
    bool requestAt(int floor);                 // Any request at this floor?

    // Button callings
    bool rawPressed[FLOORS] = {};
    bool stablePressed[FLOORS] = {};
    unsigned long buttonChanged[FLOORS] = {};
    bool bCab[FLOORS] = {};    // Cabin calls
    bool bUp[FLOORS] = {};     // Hall calls UP
    bool bDown[FLOORS] = {};   // Hall calls DOWN
};
