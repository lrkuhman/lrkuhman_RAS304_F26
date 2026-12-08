---
title: Completed PCB
---

## Overview

This is my finished **LiDAR subsystem** board: the [PCB](../06-PCB/PCB.md) from JLCPCB, hand-soldered with the parts in the [BOM](../03-BOM/BOM.md), running the [microcontroller code](../07-Microcontroller-Code/Microcontroller-Code.md). It powers the Waveshare D500 LiDAR from its own barrel-jack supply, reads every scan on the PIC18F57Q43 Curiosity Nano, and streams the point cloud to the PC while it decides whether there is an obstacle in front of the robot.

![LiDAR board working with the console](Working_PCB_LK.gif){ width="100%" }

**Figure 1:** The board running with the D500 LiDAR spinning. The LiDAR Console on the laptop shows the live point cloud, and the board's LEDs show its state.

## The Assembled Board

![Assembled LiDAR board](Completed_PCB_LK.jpg)

**Figure 2:** The assembled board, powered and running. Click any image to enlarge it.

| Area | What's on it |
| --- | --- |
| **Power input** (top right) | Barrel jack J1, 750 mA slow-blow fuse F1 in its enclosed holder, LM7805 regulator U2 with its 100 µF input and output capacitors |
| **Microcontroller** (left) | PIC18F57Q43 Curiosity Nano in two 28-pin female headers, so it can be removed. Programmed over its USB-C port. |
| **LiDAR connector** (right) | J2, the 4-pin JST connector with the white cable to the D500 |
| **Status LEDs** (right, top to bottom) | Power, DBG (red) and LIDAR (green) |
| **Jumpers** (middle) | JP1 (5 V to the Nano), JP2 (5 V to the LiDAR) and JP3 (LiDAR data to the PIC) are fitted. JP4 and JP5 (the team UART lines) are left open until the ribbon to the MASTER board is connected. |
| **Team ribbon header** (bottom right) | J3, the 2×4 header to the MASTER board (pin 1 UART in, pin 2 UART out, pin 8 GND) |
| **Button** (bottom right) | SW1, the multi-function button (see the [code page](../07-Microcontroller-Code/Microcontroller-Code.md#leds-and-button)) |
| **Name** | "LK" on the bottom left of the board and next to the Nano |

## Working Setup

![Board, LiDAR and console on the bench](Working_Setup_LK.jpg)

**Figure 3:** The full test setup: the board (left), the D500 LiDAR (middle) and the LiDAR Console on the laptop. The console shows a 9.9 Hz scan rate, about 416 packets per second, 0 CRC errors and 500 points per scan. An object in front of the LiDAR puts 25 points inside the 500 mm detection zone, so the board reports **OBSTACLE** (`1`) to the MASTER.

## Bring-Up Notes

* **JP1 must be fitted** for the board to power the Nano. Without it, the Nano only runs when its USB cable is plugged in. The Schottky diode D2 keeps the USB port and the board's 5 V rail from back-feeding each other, so USB and the barrel jack can be connected at the same time.
* **Regulator heat:** The LM7805 drops the input down to 5 V as heat, so it runs much hotter from a 12 V supply than from 9 V. It needs its heatsink when running from 12 V or the battery pack.
* **LED orientation:** The LEDs were first soldered in backwards (they didn't light but weren't damaged) and were turned around. The status LEDs are dimmed in firmware, so the resistors didn't need changing.

## Verification

| Check | Result |
| --- | --- |
| Power | Regulated 5 V rail powers the Nano and the LiDAR; the power LED lights as soon as the supply is connected |
| PCB | All parts soldered; name (LK) on the board |
| Microcontroller programmability | The Nano is programmed over USB (drag-and-drop HEX file) |
| LiDAR subsystem | LiDAR data arrives at 9.9 Hz with 0 CRC errors; obstacles inside the detection zone switch the output to the MASTER to `1` and light the red LED; with no LiDAR data the board falls back to `1` (fail-safe) |
