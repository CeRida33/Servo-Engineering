// ---------- Plotting (event log to MATLAB) ----------

// Prints one CSV line "t_ms,kind,floor" at the moment the event happens.
// kind: F = elevator reached floor, U = hall call up, D = hall call down,
//       C = cabin request. Read by plot_elevator.m.
void logEvent(char kind, int floor) {
  Serial.print(millis());
  Serial.print(',');
  Serial.print(kind);
  Serial.print(',');
  Serial.println(floor);
}
