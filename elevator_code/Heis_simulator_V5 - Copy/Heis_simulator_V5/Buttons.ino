// ---------- Buttons ----------

// 1 = up, -1 = down, 0 = centre.
int joystickDirection() {
  int yValue = analogRead(JOY_Y);

  if (yValue > JOY_HIGH) return JOYSTICK_UP_IS_HIGH ? 1 : -1;
  if (yValue < JOY_LOW) return JOYSTICK_UP_IS_HIGH ? -1 : 1;
  return 0;
}

// Debounces the buttons and registers a call on each new press.
void readFloorButtons() {
  unsigned long now = millis();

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
          bCab[f] = true;                       // REQ 11
          logEvent('C', f + 1);
        } else if (selectedDirection > 0 && f < FLOORS - 1) {
          bUp[f] = true;                        // REQ 9
          logEvent('U', f + 1);
        } else if (selectedDirection < 0 && f > 0) {
          bDown[f] = true;                      // REQ 10
          logEvent('D', f + 1);
        } else {
          invalidShown = true;                  // UP at top / DOWN at floor 1
          invalidAt = now;
        }

        displayDirty = true;
      }
    }
  }
}
