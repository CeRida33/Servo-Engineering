// Elevator simulator, 7 floors, on the All in One Servo Lab (Arduino Mega).
// DC motor = cabin, position from the motor encoder (1 floor = 1 flywheel turn).
// Stepper motor = door. Start at floor 1, door closed.
//
// One class per part of the UML class diagram, each in its own .h/.cpp:
// Elevator (state machine), Cabin, Door, Encoder, Buttons, Display, Logger.
// Pins and constants are in the .h file of the class that uses them.

#include "Logger.h"
#include "Buttons.h"
#include "Encoder.h"
#include "Cabin.h"
#include "Door.h"
#include "Elevator.h"
#include "Display.h"

// ---------- Objects ----------

Logger   logger;
Buttons  buttons;
Encoder  encoder;
Cabin    cabin;
Door     door;
Elevator elevator(cabin, door, buttons, encoder);
Display  display;

// ---------- Setup and loop ----------

void setup() {
  logger.begin();
  logger.event('F', 1);  // Start at floor 1

  cabin.begin();
  door.begin();
  encoder.begin();       // Count 0 = floor 1
  buttons.begin();
  display.begin();
}

void loop() {
  if (buttons.read()) {  // Invalid press (UP at top / DOWN at floor 1)
    display.showInvalid();
  }

  elevator.update();
  door.update();
  display.update(elevator);
  logger.position(encoder.read(), door.position());
}
