#include "Buttons.h"
#include "Logger.h"

extern Logger logger;  // The logger object lives in the main file

void Buttons::begin() {
  for (byte f = 0; f < FLOORS; ++f) {
    pinMode(BUTTONS[f], INPUT);
  }
}

// 1 = up, -1 = down, 0 = centre.
int Buttons::joystickDirection() {
  int yValue = analogRead(JOY_Y);

  if (yValue > JOY_HIGH) return JOYSTICK_UP_IS_HIGH ? 1 : -1;
  if (yValue < JOY_LOW) return JOYSTICK_UP_IS_HIGH ? -1 : 1;
  return 0;
}

// Debounces the buttons and registers a call on each new press.
// Returns true if a press was invalid (UP at top floor / DOWN at floor 1).
bool Buttons::read() {
  unsigned long now = millis();
  bool invalid = false;

  for (byte f = 0; f < FLOORS; ++f) {
    bool pressed = digitalRead(BUTTONS[f]) == HIGH;

    if (pressed != rawPressed[f]) {
      rawPressed[f] = pressed;
      buttonChanged[f] = now;
    }

    if (now - buttonChanged[f] >= DEBOUNCE_MS && pressed != stablePressed[f]) {
      stablePressed[f] = pressed;

      if (pressed) {
        int selectedDirection = joystickDirection();

        if (selectedDirection == 0) {
          bCab[f] = true;
          logger.event('C', f + 1);
        } else if (selectedDirection > 0 && f < FLOORS - 1) {
          bUp[f] = true;
          logger.event('U', f + 1);
        } else if (selectedDirection < 0 && f > 0) {
          bDown[f] = true;
          logger.event('D', f + 1);
        } else {
          invalid = true;
        }
      }
    }
  }
  return invalid;
}

bool Buttons::requestAt(int floor) {
  return bCab[floor] || bUp[floor] || bDown[floor];
}

// Cab call, or hall call in the current direction.
bool Buttons::stopHere(int floor, int dir) {
  return bCab[floor] || (dir > 0 ? bUp[floor] : bDown[floor]);
}

// Any call further in direction dir?
bool Buttons::requestAhead(int floor, int dir) {
  for (int f = floor + dir; f >= 0 && f < FLOORS; f += dir) {
    if (requestAt(f)) return true;
  }
  return false;
}

// Any call in the opposite direction, here or behind?
bool Buttons::requestOpposite(int floor, int dir) {
  bool oppositeHere = dir > 0 ? bDown[floor] : bUp[floor];
  return oppositeHere || requestAhead(floor, -dir);
}

// Will the cabin stop at the floor it is driving to? (used to slow down in time)
bool Buttons::stopsAtNextFloor(int floor, int dir) {
  int next = floor + dir;
  if (stopHere(next, dir)) return true;

  for (int f = next + dir; f >= 0 && f < FLOORS; f += dir) {
    if (requestAt(f)) return false;  // Drives on
  }
  return true;                       // Nothing beyond: stops or turns there
}

// Clears served calls on this floor
void Buttons::clearHere(int floor, int dir) {
  bCab[floor] = false;

  if (dir > 0) {
    bUp[floor] = false;
  } else {
    bDown[floor] = false;
  }
}
