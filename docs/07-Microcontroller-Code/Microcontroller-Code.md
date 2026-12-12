---
title: Microcontroller Code
---

## Overview

This is the final code for my **LiDAR subsystem** (firmware v4), which I also used to verify the hardware. It runs on the PIC18F57Q43 Curiosity Nano that plugs into my [PCB](../06-PCB/PCB.md), and it's written in C for the XC8 v3.10 compiler with no MCC-generated code.

The firmware does four things:

1. Reads the Waveshare D500 LiDAR on **UART1** (RC7, 230400 baud) and checks the CRC-8 of every 47-byte packet.
2. Once per scan (about 10 times a second), decides whether there is an obstacle in front of the robot. An obstacle means at least *min hits* points closer than the detection range, inside a ±cone around the robot's front.
3. Talks to the team's MASTER board on **UART2** over the 8-pin ribbon (RB0 = TX on pin 2, RB1 = RX on pin 1, GND on pin 8). It sends `F,DDDD,RRRR\n` (obstacle flag, closest distance in mm, detection range in mm) every 100 ms and immediately when the flag changes, and it accepts commands from the MASTER: `T` runs an LED test, and `+` / `-` change the detection range.
4. Streams the raw scan and a status frame to the PC over the Nano's USB COM port, and accepts commands that change and save every setting.

The board works as a standalone obstacle sensor: it doesn't need the PC to run. The PC console is for viewing the point cloud, tuning settings and testing.

## Downloads

| File | What it is |
| --- | --- |
| [LiDAR_Board_LK.X.zip](LiDAR_Board_LK.X.zip) | **MPLAB X project package** (source, Makefile, project configuration and prebuilt HEX). Open it in MPLAB X v6.35 or later. |
| [main.c](code/main.c) | Firmware source (firmware v4) |
| [LiDAR_Board_LK.hex](code/LiDAR_Board_LK.hex) | Prebuilt firmware. Drag it onto the CURIOSITY drive to program the Nano. |
| [LiDAR_Visualizer.html](code/LiDAR_Visualizer.html) | LiDAR Console, the PC tool shown below. Opens in Chrome or Edge. |
| [lidar_view.py](code/lidar_view.py) | Simple Python point-cloud viewer (pyserial, matplotlib, numpy) |
| [lidar_rx.c](code/master_side/owen/lidar_rx.c) / [lidar_rx.h](code/master_side/owen/lidar_rx.h) | Receiver I wrote for Owen's MASTER board: reads my board's messages, detects a lost link and sends the `T`, `+` and `-` commands |
| [main.c (MASTER)](code/master_side/owen/main.c) | Owen's MASTER code with the LiDAR display, range control, LED test, motor test, spray test and cliff readout added |
| [spray_link.c](code/master_side/owen/spray_link.c) / [spray_link.h](code/master_side/owen/spray_link.h) | MASTER side of the link to Tony's Spray board (UART1, 9600 baud, sent on RF3) |
| [cliff_link.c](code/master_side/owen/cliff_link.c) / [cliff_link.h](code/master_side/owen/cliff_link.h) | MASTER side of the cliff signal from Jae's Cliff board (RF0 input) |
| [main.c (Spray board)](code/master_side/tony/main.c) / [original](code/master_side/tony/main_original.c) | Tony's Spray board firmware with the MASTER command input enabled, and his original file |
| [main.c (Cliff board)](code/master_side/jae/main.c) / [original](code/master_side/jae/main_original.c) | Jae's Cliff board firmware with the RD2 cliff output added, and her original file |
| [motor_link.c](code/master_side/owen/motor_link.c) / [motor_link.h](code/master_side/owen/motor_link.h) | MASTER side of the drive signal to Mimi's motor board (RD3) |
| [main.c (motor board)](code/master_side/mimi/main.c) / [motor_test.c](code/master_side/mimi/motor_test.c) | Mimi's motor board firmware that follows the MASTER's drive signal, and a stand-alone motor loop test |
| [README.md](code/README.md) | Full protocol, LED, button and jumper reference |

## Programming the Board

The Nano is programmed over USB, either by clicking **Make and Program Device** in MPLAB X or by copying `LiDAR_Board_LK.hex` onto the Nano's CURIOSITY drive. The project uses these configuration bits: 64 MHz internal oscillator, watchdog off, low-voltage programming on, and a single interrupt routine (vector table off).

## Pins Used

| Signal | PIC pin | Peripheral | Connects to |
| --- | --- | --- | --- |
| LiDAR data in | RC7 | UART1 RX, 230400 baud | D500 TX (through JP3) |
| LiDAR speed control | RC6 | Left as an input | D500 PWM, so the LiDAR uses its internal 10 Hz speed |
| Team UART out | RB0 | UART2 TX | Ribbon pin 2 (through JP5) |
| Team UART in | RB1 | UART2 RX | Ribbon pin 1 (through JP4, 10 k pull-up R4) |
| Debug LED (red) | RD0 | Output, software PWM | D3 |
| LiDAR LED (green) | RD1 | Output, software PWM | D4 |
| Button | RA4 | Input, active low | SW1 (R7 pull-up, R8/C9 debounce) |
| PC link | RF0 / RF1 | UART5 TX / RX, 230400 baud | Curiosity Nano USB COM port |

## How the Code Works

* **Interrupts:** Timer0 makes a 1 ms tick. UART1 and UART5 receive into ring buffers inside the interrupt, and UART5 transmits from a ring buffer, so the main loop never waits on a serial port. Timer2 runs at 16 kHz to dim the two LEDs with 32-step software PWM.
* **Packet decoder:** Each LiDAR byte is fed through a small state machine that finds the `54 2C` header, collects 47 bytes and checks the CRC. Each good packet holds 12 points. The angle of each point is interpolated between the packet's start and end angles.
* **Obstacle decision:** At the end of each 360° scan, the board counts the points inside the cone that are closer than the range. If there are at least *min hits*, it reports an obstacle. To avoid flickering, it stays in "obstacle" until the scan is clear of everything within range plus a hysteresis distance for several scans in a row.
* **Fail-safe:** If no valid LiDAR packet arrives within the timeout (300 ms by default), the board reports "obstacle" so the robot doesn't drive blind. It can be set to go silent instead, so the MASTER's 1-second lost-board check takes over.
* **Settings:** All settings live in one 31-byte structure. The PC can read and change it at any time, and **Save** writes it to the PIC's data EEPROM with a CRC, so the board keeps the settings after power-off.

## Team Link to the MASTER Board

| Item | Default |
| --- | --- |
| Format | 9600 baud, 8N1, 3.3 V logic |
| Board sends | `F,DDDD,RRRR\n`. F is `1` for obstacle or `0` for clear, DDDD is the closest point in the detection cone in mm (`9999` = nothing there), RRRR is the detection range in mm. Example: `1,0466,0500`. Sent every 100 ms and immediately when the flag changes. |
| Board accepts | `T` = LED test (red 0.5 s, green 0.5 s, both 1 s), `+` / `-` = next longer / shorter range preset |
| LiDAR lost | Sends `1,9999,RRRR` (fail-safe obstacle) |
| MASTER side | Treats no message for 1 s as "LiDAR board lost" (PR-14), in `lidar_rx.c` |

The baud rate, message format, meaning of `1`, report period and lost-LiDAR behavior can all be changed from the console without reprogramming.

### Team Integration

* **Owen's MASTER board:** I added `lidar_rx.c` and a display task to Owen's code. His LCD shows the link state in the main menu corner, "LIDAR:CLEAR 1250mm" or "LIDAR:OBSTACLE 466mm" on the printing screen, and the message count, message age and detection range on the System Status screen. UP and DOWN on that screen change my board's range, and his LED test also runs the same pattern on my board's LEDs. His receiver listens on RD1/RD2 with TTL input levels, and his transmit pin is open-drain, using my board's R4 pull-up (JP4 on).
* **Mimi's motor board:** while printing and the LiDAR reports clear, Owen's RD3 toggles every 5 ms. Mimi's board drives both motors forward only while that toggling keeps arriving, so an obstacle, a lost LiDAR board, BACK or an unplugged cable stops the motors. Owen's Start Printing screen also has a 5-second motor test (UP) that ignores the LiDAR.
* **Tony's Spray board:** while printing and the path is clear, Owen's board sends `1` to Tony's board every 200 ms (UART1 at 9600 baud on RF3, to Tony's J2 pin 7). It sends `0` to stop. Tony's board turns the spray off if the `1` messages stop arriving. DOWN on the Start Printing screen runs a 5-second spray test. Tested working.
* **Jae's Cliff board:** Jae's RD2 output goes to Owen's RF0. High means cliff, and RF0's pull-up also reads as cliff if the wire is unplugged. Only the right sensor is used, because the left one did not respond in testing. A cliff stops the motors and spray, and the printing screen shows "PAUSED - CLIFF". The System Status screen shows `C:clear` or `C:CLIFF` live for testing.

## LEDs and Button

| Indicator | Meaning |
| --- | --- |
| **Green LED (LIDAR)** | Flickers like a hard-drive light while valid LiDAR packets arrive; off when there's no data |
| **Red LED (DBG)** | On while reporting **obstacle** to the MASTER. Blinks 1–4 times after a range change; fast blink means STOP is latched. |
| **Brightness** | Both LEDs are dimmed in software (default 6 of 32) |

The button SW1 has five selectable modes. In the default **Combo** mode, a short press moves to the next detection-range preset (300, 500, 800 or 1200 mm) and holding it for 1 s forces "obstacle" while it's held, which tests the MASTER's stop response. The other modes are range only, test hold, a latched STOP, and setting the robot's front toward the closest object.

## LiDAR Console

![LiDAR Console](LiDAR_Console_LK.png)

**Figure 1:** The LiDAR Console in Edge. It shows the point cloud with the robot's front at the top, the amber detection cone, the value sent to the MASTER, telemetry, a 30-second front-distance chart and an event log. This screenshot was taken right after the board was unplugged, so it shows OFFLINE over the last scan. Click the image to enlarge it.

The console connects to the board through the browser's Web Serial API (Chrome or Edge). Every setting is a slider or switch that applies to the board immediately:

| Group | Settings |
| --- | --- |
| Detection | Range, cone half-angle, min hits (sensitivity), hysteresis, clear delay |
| Filtering | Ignore returns closer than X (the robot's own frame), minimum return strength |
| Orientation | Front offset, aim at the nearest object, click on the scope to aim |
| Range presets | The four ranges SW1 cycles through |
| Button SW1 | One of the five modes above |
| Team link | Baud rate, format, meaning of `1`, report period, LiDAR-lost behavior and timeout |
| Board LEDs | Brightness, flicker or steady green LED |

It also has test buttons (force obstacle, latch STOP, next range, aim) and a demo mode with a simulated room, so it can be used without the board.

## Verification Results

| Test | Result |
| --- | --- |
| Program the Nano over USB | Passed. Programmed by copying the HEX file onto the CURIOSITY drive. |
| LiDAR packets received | Passed. 9.9 Hz scan rate, about 416 packets/s, 500 points per scan, **0 CRC errors** (Figure 1 on the [Completed PCB](../08-Completed-PCB/Completed-PCB.md) page) |
| Obstacle detection | Passed. Objects placed in front of the LiDAR switch the output to `1` and the red LED on; removing them switches it back to `0`. |
| Fail-safe | Passed. With the LiDAR unpowered, the board reports `1` and the console shows "LiDAR lost - fail-safe". |
| Settings over USB | Passed. Read, change, save to EEPROM, revert and defaults all checked; saved settings are still there after the board restarts. |
| Team link to the MASTER | Passed. Owen's LCD shows the obstacle flag, closest distance and range from my board, and switches to "LIDAR:OBSTACLE" when something is placed in front of the LiDAR. |
| Commands from the MASTER | Passed. Owen's LED test runs the red/green/both pattern on my board's LEDs, and UP/DOWN on his System Status screen change my detection range. |
