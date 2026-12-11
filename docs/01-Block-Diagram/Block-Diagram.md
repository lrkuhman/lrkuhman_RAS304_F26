---
title: Individual Block Diagram
---

## Overview

Power and data flow for my LiDAR subsystem in the final design. It connects to the MASTER board (Owen C.) through Connector 1 in the [team block diagram](https://ras4-f26-2028-team-1.github.io/RAS304-F26-team1.github.io/06-team-block-diagram/).

![LiDAR subsystem block diagram](LiDAR_Block_Diagram_LK.png)

**Figure 1:** LiDAR subsystem block diagram (final design).

## Blocks

* **Power source:** 3S Li-ion pack (9.0–12.6 V) into J1, or a 9 V adapter on the bench.
* **Protection and regulation:** 750 mA fuse (F1), then the LM7805 (U2) makes +5 V.
* **Power levels:** +5 V to the LiDAR and the Nano's VBUS. The Nano makes 3.3 V. Common ground, including ribbon pin 8.
* **Sensor:** D500 LiDAR TX to RC7 (UART1, 230400 baud). PWM is left unconnected.
* **Actuator:** None.
* **Debugging:** LEDs on RD0 and RD1, pushbutton on RA4.
* **Team connection:** UART2 at 9600 baud, 8N1. RB0 TX to ribbon pin 2 sends `F,DDDD,RRRR` (obstacle flag, closest distance in mm, detection range in mm) every 100 ms. Ribbon pin 1 to RB1 RX receives the MASTER's commands: `T` (LED test), `+` and `-` (change the detection range).

## How Each Block Meets the Product Requirements

The numbers refer to the team's [product requirements](https://ras4-f26-2028-team-1.github.io/RAS304-F26-team1.github.io/product-requirements/).

| Block | Product requirement | How the block helps meet it |
| --- | --- | --- |
| **ToF LiDAR (D500)** | PR-9 Obstacle stop (stop at least 30 cm before an obstacle) | The D500 scans 360° about 10 times a second, out to several meters. The firmware checks a cone in front of the robot against a detection range that defaults to 500 mm, so the MASTER is told to stop well before the 30 cm limit, even allowing for the robot's stopping distance. |
| **Curiosity Nano (UART1, firmware)** | PR-9, PR-13 Safe start-up | The PIC reduces each 500-point scan to one obstacle flag plus the closest distance. If no valid LiDAR packet arrives for 300 ms, it reports "obstacle" (fail-safe), so the robot can't drive blind if the LiDAR isn't running at start-up or stops later. |
| **Connector 1 (UART2 to the MASTER)** | PR-14 Detect lost boards (within 1 s) | The board sends a message every 100 ms, so the MASTER can treat 1 s with no message as "LiDAR board lost" and stop. Owen's code shows "NO LIDAR" on the LCD when that happens. |
| **Connector 1 (commands from the MASTER)** | PR-15 Status display | The MASTER's LCD shows the LiDAR state, closest distance and detection range from the message. Its buttons can change the range and run an LED test on my board through the `+`, `-` and `T` commands. |
| **Power source, fuse F1, regulator U2** | PR-2 Battery runtime (at least 4 hours) | The +5 V rail needs 502.5 mA including the 25% margin, so the 3000 mAh pack runs the board for about 6 hours ([Power Budget](../05-Power-Budget/Power-Budget.md)). The fuse protects the battery and wiring if a part fails short. |
| **J1, J2 and the Nano headers** | PR-17 Swappable subsystems (under 5 minutes, no tools) | The battery (barrel jack), the LiDAR (JST connector) and the MASTER (ribbon cable) all unplug by hand, and the Nano sits in headers, so the board can be replaced without tools. |
| **Pushbutton SW1** | PR-11 Emergency stop (testing) | Holding SW1 forces "obstacle", which tests the MASTER's stop response without putting anything in front of the robot. |
| **Debug LEDs** | PR-13, PR-14 (bring-up and troubleshooting) | The green LED flickers on every valid LiDAR packet and the red LED shows when an obstacle is being reported, so a missing sensor or a stop condition is visible without a PC. |
| **Whole board** | PR-18 Open source | The firmware, PC console, KiCad files and this diagram's source files are published on GitHub (see [Resources](../10-Resources/Resources.md)). |

## Changes Since the First Version

* Added the power path (battery, fuse, regulator).
* Changed the LiDAR link to TX only (the D500 has no RX line).
* Added the LEDs and pushbutton, and labeled each connection.
* **Final design:** the team link now runs at 9600 baud (the MASTER board's rate) and is two-way. The board sends the obstacle flag, closest distance and detection range, and the MASTER can send commands back.

## Source Files

* Block diagram source (draw.io): [LiDAR_Block_Diagram_LK.drawio](LiDAR_Block_Diagram_LK.drawio)
* ZIP of the source and image files: [LiDAR_Block_Diagram_LK_source.zip](LiDAR_Block_Diagram_LK_source.zip)
