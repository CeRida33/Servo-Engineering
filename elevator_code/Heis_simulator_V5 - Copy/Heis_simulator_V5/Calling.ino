// ---------- Callings

// Finnes det et anrop i etasjen?
bool requestAt(int floor) {
  return bCab[floor] || bUp[floor] || bDown[floor];
}

// Skal heisen stoppe her? Heisknapp, eller etasjeknapp i samme retning.
bool stopHere() {
  return bCab[currentFloor] ||
         (direction > 0 ? bUp[currentFloor] : bDown[currentFloor]);
}

// Finnes det anrop lenger fram i retning dir?
bool requestAhead(int dir) {
  for (int f = currentFloor + dir; f >= 0 && f < FLOORS; f += dir) {
    if (requestAt(f)) return true;
  }
  return false;
}

// Finnes det anrop i motsatt retning (her eller bak heisen)?
bool requestOpposite() {
  bool oppositeHere = direction > 0 ? bDown[currentFloor] : bUp[currentFloor];
  return oppositeHere || requestAhead(-direction);
}

// Sletter anropene som er betjent i denne etasjen (REQ 13).
void clearButtonsHere() {
  bCab[currentFloor] = false;

  if (direction > 0) {
    bUp[currentFloor] = false;
  } else {
    bDown[currentFloor] = false;
  }
}