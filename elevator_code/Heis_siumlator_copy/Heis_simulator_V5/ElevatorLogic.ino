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
        logEvent('F', currentFloor + 1);
        setState(DECIDE);
      } else if (wrongWay) {
        enterFault("FAULT: wrong way");
      } else if (now - travelStarted >= MOVE_TIMEOUT_MS) {
        enterFault("FAULT: timeout");
      } else {
        updateCabinSpeed(count);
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


