#pragma once
#include <Arduino.h>
#include <LiquidCrystal.h>
#include "Elevator.h"

const byte FLOOR_LEDS[FLOORS] = {48, 47, 46, 45, 44, 43, 42};  // Floor light 1-7
const byte LCD_BACKLIGHT = 4;
const unsigned long MESSAGE_MS = 1000;  // "Invalid choice" display time

// Shows floor, door and status on the LCD and the floor lights.
class Display {
  public:
    Display() : lcd(41, 40, 37, 36, 35, 34) {}  // LCD pins
    void begin();                    // Call once in setup()
    void showInvalid();              // Show "Invalid choice" for MESSAGE_MS
    void update(Elevator& elevator); // Call every loop. Redraws only on change.

  private:
    void printLine(byte row, const char *text);
    const char *doorText(State state);
    const char *statusText(Elevator& elevator);

    LiquidCrystal lcd;
    bool invalidShown = false;
    unsigned long invalidAt = 0;
    bool dirty = true;               // true = redraw on next update()

    // What is shown now, to see when something changed
    State shownState = DECIDE;
    int shownFloor = -1;
    int shownDirection = 0;
};
