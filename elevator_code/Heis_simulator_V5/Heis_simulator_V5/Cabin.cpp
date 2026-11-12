#include "Cabin.h"

void Cabin::begin() {
  pinMode(PWM_PIN, OUTPUT);
  pinMode(PHASE_PIN, OUTPUT);
  pinMode(DECAY_PIN, OUTPUT);
  stop();
  digitalWrite(DECAY_PIN, LOW);
}

void Cabin::stop() {
  pwm = 0;
  analogWrite(PWM_PIN, 0);
}

// From rest: start slow and ramp up. Passing a floor: keep the speed.
void Cabin::drive(int dir, long count) {
  if (pwm == 0) {
    rampStart = count;
    pwm = MIN_PWM;
  }

  digitalWrite(PHASE_PIN, (dir > 0) == UP_PHASE_HIGH ? HIGH : LOW);
  analogWrite(PWM_PIN, pwm);
}

void Cabin::updateSpeed(long count, long target, bool slowDown) {
  long ramp = min(abs(count - rampStart), RAMP_COUNTS);

  if (slowDown) {
    ramp = min(ramp, abs(target - count));
  }

  pwm = MIN_PWM + (MOTOR_PWM - MIN_PWM) * ramp / RAMP_COUNTS;
  analogWrite(PWM_PIN, pwm);
}
