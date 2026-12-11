# LiDAR Board Firmware and Console (OpenField, Team 101)

Firmware for the LiDAR subsystem PCB: a PIC18F57Q43 Curiosity Nano reading a Waveshare D500 LiDAR. This is firmware v3, so every setting can be changed live from the PC and saved on the board.

## Files

| File | What it is |
| --- | --- |
| `main.c` | Board firmware. The default settings are in `CFG_DEFAULT`. |
| `LiDAR_Board_LK.hex` | Prebuilt firmware. |
| `LiDAR_Visualizer.html` | **LiDAR Console.** It shows the point cloud and lets you change and test every setting. |
| `Open_Visualizer.bat` | Opens the console in Microsoft Edge. |
| `lidar_view.py` | Simple Python point-cloud viewer, kept as a backup. |
| `master_side/owen/` | Owen's MASTER project with the LiDAR receiver and LCD display added (see its README.txt). |

## Program the Nano

There are two ways to do it:

* **Drag and drop:** copy `LiDAR_Board_LK.hex` onto the CURIOSITY drive.
* **MPLAB X:** click *Make and Program Device*.

## LiDAR Console

1. Double-click `Open_Visualizer.bat`. Edge or Chrome is required, because Firefox can't open serial ports.
2. Click **CONNECT**, then pick the Curiosity Nano's COM port. Next time it reconnects by itself.
3. Change settings with the sliders. They apply to the board immediately.
4. Click **SAVE TO BOARD** to keep them after power-off. They're stored in the PIC's EEPROM.

Only one program can use the COM port at a time, so close the Python viewer, Tera Term and similar tools first. **DEMO** runs a simulated room, so you can try the console without the board.

On the scope you can do the following:

* Drag the amber arc to set the range.
* Use the mouse wheel to zoom.
* Use **Click to aim** (or press A), then click a direction to set the robot's front.

Keyboard shortcuts:

* **Space** freezes the display.
* **F** holds a forced obstacle while the key is down.
* **N** moves to the next range preset.

## Link to the MASTER board (UART2 on the ribbon)

| Item | Default (all changeable in the console) |
| --- | --- |
| Pins | RB0 TX to ribbon pin 2 (JP5); RB1 RX from ribbon pin 1 (JP4); GND on pin 8 |
| Format | 9600 baud, 8N1, 3.3 V |
| Board sends | `F,DDDD,RRRR\n`: F is `1` for obstacle or `0` for clear, DDDD is the closest point in the detection cone in mm (4 digits, `9999` = nothing there), RRRR is the detection range in mm. For example `1,0466,0500\n`. Sent every 100 ms and immediately when the flag changes. |
| Board accepts | `T` = LED test (red 0.5 s, green 0.5 s, both 1 s); `+` / `-` = next longer / shorter range preset |
| LiDAR lost | The board sends `1,9999,RRRR` (fail-safe). It can be set to stop sending instead. |

The MASTER board should treat **no message for 1 s** as "LiDAR board lost". `master_side/owen/RAS304_PCB.X/lidar_rx.c` does this.

## PC protocol (USB COM port, 230400 baud)

The board sends three kinds of frames to the PC. Every frame ends with a CRC-8 (polynomial 0x4D):

| Frame | Header | Length |
| --- | --- | --- |
| Raw LiDAR packets | `54 2C` | 47 bytes |
| Status, 10 per second | `A5 5A` | 30 bytes |
| Config | `A5 5B` | 36 bytes |

Commands from the PC use the format `C3 3C cmd len payload crc`:

| Command | Name | What it does |
| --- | --- | --- |
| 1 | GET | Asks for the current config |
| 2 | SET | Sends a new config (the 31-byte layout in `main.c`) |
| 3 | SAVE | Writes the config to EEPROM |
| 4 | DEFAULTS | Loads the default settings |
| 5 | ACTION | Runs one action, listed below |

The ACTION codes are:

| Code | Action |
| --- | --- |
| 1 | Aim front at the nearest object |
| 2 | Toggle the latched STOP |
| 3 | Force obstacle on |
| 4 | Force obstacle off |
| 5 | Next range preset |
| 6 | Revert to the settings stored in EEPROM |

## LEDs

* **Green (LIDAR):** flickers like a hard-drive light while good LiDAR packets arrive, and is off when there's no data. Panel 07 in the console can switch it to steady-on instead.
* **Brightness:** both LEDs are dimmed in software (panel 07, 0–32, default 6). Save to board to keep it.
* **Red (DEBUG):** on while reporting **obstacle** to the MASTER.
* **Red blinking 1–4 times:** the range just changed to preset P1 through P4.
* **Red fast blink:** STOP is latched.

## Button SW1 (mode chosen in the console)

| Mode | Press | Hold |
| --- | --- | --- |
| Combo (default) | Next range preset | After 1 s: sends obstacle while held |
| Range only | Next range preset | – |
| Test hold | – | Sends obstacle while held |
| Stop latch | Toggles a latched STOP | – |
| Set front | Next range preset | After 2 s: front points toward the closest object within 1.5 m |

## Jumpers

* **JP1, JP2 and JP3** must be on.
* **JP4 and JP5** should be on when the link to the MASTER board is connected.

When USB is plugged in, you can take JP1 off so the PC powers the Nano. The LiDAR always needs the barrel-jack supply.
