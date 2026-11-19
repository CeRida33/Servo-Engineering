# Elevator Simulator V5

A 7-floor elevator simulator for the All in One Servo Lab (Arduino Mega 2560), MAS246 Servo Engineering, UiA.

- **DC motor** = cabin (position from the motor encoder, 1 floor = 1 flywheel turn)
- **Stepper motor** = door
- **Floor buttons + joystick** = requests (centre = cabin, up/down = hall call)
- **LCD + floor lights** = status

## Files

One class per box in the UML class diagram, each in its own `.h`/`.cpp`:

| Class | Job |
|---|---|
| `Elevator` | State machine: decides where to go, stops, opens and closes |
| `Cabin` | Drives the DC motor with a speed ramp |
| `Door` | Opens and closes the door with the stepper motor |
| `Encoder` | Counts encoder pulses (cabin position) |
| `Buttons` | Reads buttons and joystick, stores requests |
| `Display` | LCD and floor lights |
| `Logger` | Sends events and positions over serial for MATLAB |

`main.ino` creates the objects and runs `setup()` and `loop()`.
Arduino requires the `.ino` file to have the same name as its folder, so the folder is called `main` too.
`dac.h`/`dac.cpp` set the door motor current (from the lab).

## Use

1. Open `main/main.ino` in the Arduino IDE, board **Arduino Mega 2560**.
2. Upload. The elevator starts at floor 1 with the door closed.
3. Press a floor button: joystick centre = cabin request, up/down = hall call.

## Plotting

The Arduino prints `t_ms,kind,value` at 115200 baud. Run `Plotting/elevator_log.m` in MATLAB to log a scenario to Excel and plot it (see the settings at the top of the script).
