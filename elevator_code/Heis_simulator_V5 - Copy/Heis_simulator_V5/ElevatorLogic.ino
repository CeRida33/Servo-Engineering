// ---------- Elevator logic ----------

// State machine, called every loop. Never blocks.
void updateElevator() {
  unsigned long now = millis();

  switch (state) {
    case DECIDE:
      if (stopHere()) {
        startStopping();
      } else if (requestAhead(direction)) {
        startOneFloorMove();
      } else if (requestOpposite()) {
        stopCabin();
        direction = -direction;
        displayDirty = true;
      } else {
        stopCabin();
      }
      break;

    case MOVING: {
      long count = readMotorCount();
      bool arrived = direction > 0 ? count >= targetCount
                                   : count <= targetCount;
      bool wrongWay = direction > 0 ? count < startCount - WRONG_WAY_COUNTS
                                    : count > startCount + WRONG_WAY_COUNTS;

      if (arrived) {
        currentFloor += direction;
        setState(DECIDE);
      } else if (wrongWay) {
        enterFault("FAULT: wrong way");
      } else if (now - travelStarted >= MOVE_TIMEOUT_MS) {
        enterFault("FAULT: timeout");
      }
      break;
    }

    case STOPPING:
      // Standstill = count almost unchanged over SETTLE_MS.
      if (now - lastStillCheck >= SETTLE_MS) {
        long count = readMotorCount();

        if (abs(count - lastCount) <= STILL_COUNTS) {
          startOpening();
        }

        lastCount = count;
        lastStillCheck = now;
      }
      break;

    case DOOR_OPEN:
      if (now - doorOpened >= DOOR_HOLD_MS) {
        startClosing();
      }
      break;

    default:  // OPENING/CLOSING: updateDoor(). FAULT: wait for reset.
      break;
  }

  updateDoor();
}

// ---------- LCD ----------

// Writes a full 16-char line, padded with spaces.
void printLine(byte row, const char *text) {
  lcd.setCursor(0, row);
  byte n = lcd.print(text);
  while (n++ < 16) lcd.write(' ');
}

// REQ 7
const char *doorText() {
  if (state == DOOR_OPEN) return "OPEN";
  if (state == OPENING || state == CLOSING) return "HALF";
  return "CLOSED";
}

const char *statusText() {
  if (state == FAULT) return faultText;
  if (invalidShown) return "Invalid choice";

  switch (state) {
    case MOVING:    return direction > 0 ? "Moving UP" : "Moving DOWN";
    case STOPPING:  return "Stopping";
    case OPENING:   return "Door opening";
    case DOOR_OPEN: return direction > 0 ? "Door open UP" : "Door open DOWN";
    case CLOSING:   return "Door closing";
    default:        return "Idle";
  }
}

// Redraws LEDs and LCD only when something changed.
void updateDisplay() {
  if (invalidShown && millis() - invalidAt >= MESSAGE_MS) {
    invalidShown = false;
    displayDirty = true;
  }

  if (!displayDirty) return;
  displayDirty = false;

  for (byte f = 0; f < FLOORS; ++f) {
    digitalWrite(FLOOR_LEDS[f], f == currentFloor ? HIGH : LOW);
  }

  char line[17];
  snprintf(line, sizeof line, "Fl:%d Door:%s", currentFloor + 1, doorText());
  printLine(0, line);
  printLine(1, statusText());
}

#if DEBUG
// Prints count and target every 200 ms.
void debugPrint() {
  static unsigned long lastPrint = 0;

  if (millis() - lastPrint < 200) return;
  lastPrint = millis();

  Serial.print(readMotorCount());
  Serial.print(' ');
  Serial.println(targetCount);
}
#endif
