// ---------- HEISLOGIKK ----------

// Tilstandsmaskinen. Kalles hver runde i loop(), blokkerer aldri.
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
        enterFault("FEIL: feil vei");
      } else if (now - travelStarted >= MOVE_TIMEOUT_MS) {
        enterFault("FEIL: tidsfrist");
      }
      break;
    }

    case STOPPING:
      // Sammenlign tellingen hvert SETTLE_MS. Nesten uendret = star stille.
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

    default:  // OPENING/CLOSING styres av updateDoor(). FAULT: star til reset.
      break;
  }

  updateDoor();
}

// ---------- LCD ----------

// Skriver en hel linje med mellomrom bak, sa den ikke ma viskes ut forst.
void printLine(byte row, const char *text) {
  lcd.setCursor(0, row);
  byte n = lcd.print(text);
  while (n++ < 16) lcd.write(' ');
}

// Dorens tilstand.
const char *doorText() {
  if (state == DOOR_OPEN) return "APEN";
  if (state == OPENING || state == CLOSING) return "HALV";
  return "LUKKET";
}

const char *statusText() {
  if (state == FAULT) return faultText;
  if (invalidShown) return "Ugyldig valg";

  switch (state) {
    case MOVING:    return direction > 0 ? "Kjorer OPP" : "Kjorer NED";
    case STOPPING:  return "Stopper";
    case OPENING:   return "Dor apner";
    case DOOR_OPEN: return direction > 0 ? "Dor APEN OPP" : "Dor APEN NED";
    case CLOSING:   return "Dor lukker";
    default:        return "Ledig";
  }
}

// Tegner LED og LCD bare nar noe er endret (displayDirty).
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
  snprintf(line, sizeof line, "Etg:%d Dor:%s", currentFloor + 1, doorText());
  printLine(0, line);
  printLine(1, statusText());
}

#if DEBUG
// Skriver telling og mal hvert 200 ms (se testplanen).
void debugPrint() {
  static unsigned long lastPrint = 0;

  if (millis() - lastPrint < 200) return;
  lastPrint = millis();

  Serial.print(readMotorCount());
  Serial.print(' ');
  Serial.println(targetCount);
}
#endif