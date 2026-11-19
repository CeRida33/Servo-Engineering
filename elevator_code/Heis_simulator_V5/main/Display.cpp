#include "Display.h"

void Display::begin() {
  for (byte f = 0; f < FLOORS; ++f) {
    pinMode(FLOOR_LEDS[f], OUTPUT);
  }

  pinMode(LCD_BACKLIGHT, OUTPUT);
  digitalWrite(LCD_BACKLIGHT, HIGH);
  lcd.begin(16, 2);
}

void Display::showInvalid() {
  invalidShown = true;
  invalidAt = millis();
  dirty = true;
}

// Writes a full 16-char line, padded with spaces.
void Display::printLine(byte row, const char *text) {
  lcd.setCursor(0, row);
  byte n = lcd.print(text);
  while (n++ < 16) lcd.write(' ');
}

// Display shows when door is half open, open or closed
const char *Display::doorText(State state) {
  if (state == DOOR_OPEN) return "OPEN";
  if (state == OPENING || state == CLOSING) return "HALF";
  return "CLOSED";
}

const char *Display::statusText(Elevator& elevator) {
  State state = elevator.getState();
  bool up = elevator.getDirection() > 0;

  if (state == FAULT) return elevator.getFaultText();
  if (invalidShown) return "Invalid choice";

  switch (state) {
    case MOVING:    return up ? "Moving UP" : "Moving DOWN";
    case STOPPING:  return "Stopping";
    case OPENING:   return "Door opening";
    case DOOR_OPEN: return up ? "Door open UP" : "Door open DOWN";
    case CLOSING:   return "Door closing";
    default:        return "Idle";
  }
}

// Redraws LEDs and LCD only when something changed.
void Display::update(Elevator& elevator) {
  if (invalidShown && millis() - invalidAt >= MESSAGE_MS) {
    invalidShown = false;
    dirty = true;
  }

  State state = elevator.getState();
  int floor = elevator.getFloor();
  int direction = elevator.getDirection();

  if (state != shownState || floor != shownFloor || direction != shownDirection) {
    shownState = state;
    shownFloor = floor;
    shownDirection = direction;
    dirty = true;
  }

  if (!dirty) return;
  dirty = false;

  for (byte f = 0; f < FLOORS; ++f) {
    digitalWrite(FLOOR_LEDS[f], f == floor ? HIGH : LOW);
  }

  char line[17];
  snprintf(line, sizeof line, "Fl:%d Door:%s", floor + 1, doorText(state));
  printLine(0, line);
  printLine(1, statusText(elevator));
}
