#include "Elevator.h"
#include "Logger.h"

extern Logger logger;  // The logger object lives in the main file

// Stores references to the parts, so the elevator uses the same objects as the main file.
Elevator::Elevator(Cabin& c, Door& d, Buttons& b, Encoder& e)
  : cabin(c), door(d), buttons(b), encoder(e) {}

// Motor off; the door opens only at standstill.
void Elevator::startStopping() {
  cabin.stop();
  lastCount = encoder.read();
  lastStillCheck = millis();
  state = STOPPING;
}

// Moves one floor in the current direction. Door must be closed.
void Elevator::startOneFloorMove() {
  if (!door.isClosed()) return;

  int nextFloor = currentFloor + direction;
  if (nextFloor < 0 || nextFloor >= FLOORS) return;

  startCount = encoder.read();
  targetCount = nextFloor * COUNTS_PER_FLOOR;  // Absolute target, no drift
  cabin.drive(direction, startCount);

  travelStarted = millis();
  state = MOVING;
}

// Stops the motor; stays in FAULT until reset.
void Elevator::enterFault(const char *text) {
  cabin.stop();
  faultText = text;
  state = FAULT;
}

void Elevator::update() {
  unsigned long now = millis();

  switch (state) {
    case DECIDE:
      if (buttons.stopHere(currentFloor, direction)) {
        startStopping();
      } else if (buttons.requestAhead(currentFloor, direction)) {
        startOneFloorMove();
      } else if (buttons.requestOpposite(currentFloor, direction)) {
        cabin.stop();
        direction = -direction;
      } else {
        cabin.stop();
      }
      break;

    case MOVING: {
      long count = encoder.read();
      bool arrived = direction > 0 ? count >= targetCount
                                   : count <= targetCount;
      bool wrongWay = direction > 0 ? count < startCount - WRONG_WAY_COUNTS
                                    : count > startCount + WRONG_WAY_COUNTS;

      if (arrived) {
        currentFloor += direction;
        logger.event('F', currentFloor + 1);
        state = DECIDE;
      } else if (wrongWay) {
        enterFault("FAULT: wrong way");
      } else if (now - travelStarted >= MOVE_TIMEOUT_MS) {
        enterFault("FAULT: timeout");
      } else {
        bool slowDown = buttons.stopsAtNextFloor(currentFloor, direction);
        cabin.updateSpeed(count, targetCount, slowDown);
      }
      break;
    }

    case STOPPING:
      // Standstill = count almost unchanged over SETTLE_MS.
      if (now - lastStillCheck >= SETTLE_MS) {
        long count = encoder.read();

        if (abs(count - lastCount) <= STILL_COUNTS) {
          door.open();
          state = OPENING;
        }

        lastCount = count;
        lastStillCheck = now;
      }
      break;

    case OPENING:
      if (door.isOpen()) {
        buttons.clearHere(currentFloor, direction);  // Only when fully open
        doorOpened = now;
        state = DOOR_OPEN;
      }
      break;

    case DOOR_OPEN:
      if (now - doorOpened >= DOOR_HOLD_MS) {
        door.close();
        state = CLOSING;
      }
      break;

    case CLOSING:
      if (door.isClosed()) {
        state = DECIDE;  // Only now can the cabin move again
      }
      break;

    case FAULT:  // Wait for reset
      break;
  }
}
