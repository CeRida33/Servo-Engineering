// ---------- Plotting (log to MATLAB) ----------

const unsigned long LOG_INTERVAL_MS = 20;  // Position sample rate: 50 Hz

// Prints one CSV line "t_ms,kind,value" at the moment the event happens.
// kind: F = reached floor, U = hall call up, D = hall call down,
//       C = cabin request (value = floor 1-7). Read by elevator_log.m.
void logEvent(char kind, long value) {
  Serial.print(millis());
  Serial.print(',');
  Serial.print(kind);
  Serial.print(',');
  Serial.println(value);
}

// Every LOG_INTERVAL_MS: cabin position (P, value = motorCount)
// and door position (O, value = 0 closed ... DOOR_HALF_STEPS open).
void logPosition() {
  static unsigned long lastLog = 0;
  if (millis() - lastLog < LOG_INTERVAL_MS) return;
  lastLog = millis();

  logEvent('P', readMotorCount());
  logEvent('O', doorPosition);
}
