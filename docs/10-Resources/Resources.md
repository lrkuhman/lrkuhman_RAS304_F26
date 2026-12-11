---
title: Resources
---

## Overview

All final design files for my **LiDAR subsystem**, in one place. Every file is stored in this website's GitHub repository.

![Assembled and tested LiDAR board](../08-Completed-PCB/Completed_PCB_LK.jpg)
**Figure 1:** The final LiDAR board. Click the image to enlarge it.

## Final MPLAB X Code Project

| File | What it is |
| --- | --- |
| [LiDAR_Board_LK.X.zip](../07-Microcontroller-Code/LiDAR_Board_LK.X.zip) | **Final MPLAB X project (firmware v4).** Contains the firmware source (`main.c`), Makefile, project configuration, prebuilt HEX, the LiDAR Console (`LiDAR_Visualizer.html`), the Python viewer, and the MASTER-side and motor-board code under `master_side/`. Open it in MPLAB X v6.35 or later with XC8 v3.10. |

How the code works, the team link protocol and the test results are on the [Microcontroller Code](../07-Microcontroller-Code/Microcontroller-Code.md) page.

## Hardware Design Files

| File | What it is |
| --- | --- |
| [LiDAR_Subsystem_LK_PCB.zip](../06-PCB/LiDAR_Subsystem_LK_PCB.zip) | Final KiCad ECAD project: schematic, PCB, custom symbol library (`LK_CustomParts`) and footprint library (`Footprints_LK`) |
| [Kuhman_Landon_Team101.zip](../06-PCB/Kuhman_Landon_Team101.zip) | Gerber and drill files sent to JLCPCB |
| [LiDAR_Subsystem_LK_Schematic.pdf](../04-Schematic/LiDAR_Subsystem_LK_Schematic.pdf) | High-resolution schematic PDF |
| [PCB_Layout_LK.pdf](../06-PCB/PCB_Layout_LK.pdf) | PCB layout at 1:1 scale |
| [LiDAR_Block_Diagram_LK_source.zip](../01-Block-Diagram/LiDAR_Block_Diagram_LK_source.zip) | Block diagram source (draw.io) and image |
| [PowerBudget-LiDAR.xlsx](../05-Power-Budget/PowerBudget-LiDAR.xlsx) | Power budget spreadsheet |
| [BOM_LiDAR_LK.xlsx](../03-BOM/BOM_LiDAR_LK.xlsx) | Bill of materials spreadsheet |
