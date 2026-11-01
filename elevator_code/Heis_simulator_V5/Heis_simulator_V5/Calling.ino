// ---------- Calls ----------

bool requestAt(int floor) {
  return bCab[floor] || bUp[floor] || bDown[floor];
}

// Cab call, or hall call in the current direction.
bool stopHere() {
  return bCab[currentFloor] ||
         (direction > 0 ? bUp[currentFloor] : bDown[currentFloor]);
}

// Any call further in direction dir?
bool requestAhead(int dir) {
  for (int f = currentFloor + dir; f >= 0 && f < FLOORS; f += dir) {
    if (requestAt(f)) return true;
  }
  return false;
}

// Any call in the opposite direction, here or behind?
bool requestOpposite() {
  bool oppositeHere = direction > 0 ? bDown[currentFloor] : bUp[currentFloor];
  return oppositeHere || requestAhead(-direction);
}

// Will the cabin stop at the floor it is driving to? (used to slow down in time)
bool stopsAtNextFloor() {
  int next = currentFloor + direction;
  if (bCab[next] || (direction > 0 ? bUp[next] : bDown[next])) return true;

  for (int f = next + direction; f >= 0 && f < FLOORS; f += direction) {
    if (requestAt(f)) return false;  // Drives on
  }
  return true;                       // Nothing beyond: stops or turns there
}

// Clears served calls on this floor (REQ 13).
void clearButtonsHere() {
  bCab[currentFloor] = false;

  if (direction > 0) {
    bUp[currentFloor] = false;
  } else {
    bDown[currentFloor] = false;
  }
}
