// ---------- KNAPPER ----------

// Leser joysticken: 1 = opp, -1 = ned, 0 = midten.
int joystickDirection() {
  int yValue = analogRead(JOY_Y);

  if (yValue > JOY_HIGH) return JOYSTICK_UP_IS_HIGH ? 1 : -1;
  if (yValue < JOY_LOW) return JOYSTICK_UP_IS_HIGH ? -1 : 1;
  return 0;
}

// Debouncer knappene og registrerer et anrop ved hvert nytt trykk.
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
        // Joysticken leses bare nar en knapp faktisk trykkes.
        int selectedDirection = joystickDirection();

        if (selectedDirection == 0) {
          bCab[f] = true;                       // Heisknapp (REQ 11)
        } else if (selectedDirection > 0 && f < FLOORS - 1) {
          bUp[f] = true;                        // OPP-knapp (REQ 9)
        } else if (selectedDirection < 0 && f > 0) {
          bDown[f] = true;                      // NED-knapp (REQ 10)
        } else {
          invalidShown = true;                  // OPP i etg 5 / NED i etg 1
          invalidAt = now;
        }

        displayDirty = true;
      }
    }
  }
}