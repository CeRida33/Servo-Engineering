#include "Logger.h"


void Logger::begin() {
  Serial.begin(115200);
  Serial.println("t_ms,kind,value");  // CSV header
}

void Logger::event(char kind, long value) {
  Serial.print(millis());
  Serial.print(',');
  Serial.print(kind);
  Serial.print(',');
  Serial.println(value);
}

void Logger::position(long cabinCount, int doorPos) {
  if (millis() - lastLog < INTERVAL_MS) return;
  lastLog = millis();

  event('P', cabinCount);
  event('O', doorPos);
}
