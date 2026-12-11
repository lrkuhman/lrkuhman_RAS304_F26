---
title: Welcome
---
<center>
<font size= "6">Landon Kuhman Datasheet</font><br>
as part of<br>
<font size= "8"> OpenField</font><br>
for<br>
<font size= "5"> Team 1 (Group 101) </font><br>

<em>Last updated: December 10, 2026</em>
</center>

## Introduction

This datasheet documents my individual subsystem, the **LiDAR subsystem**, for OpenField, our RAS 304 team project. It collects the block diagram, component selections, bill of materials, schematic, power budget, PCB, code and final results for the LiDAR board.

![My LiDAR board working, with the live point cloud in the LiDAR Console](08-Completed-PCB/Working_PCB_LK.gif){ width="100%" }
**Figure 1:** My final LiDAR board running with the D500 LiDAR spinning. The LiDAR Console on the laptop shows the live point cloud.

### Project Summary

OpenField is an open-source robot that sprays field lines, construction floor plans and temporary road markings using ordinary inverted spray-paint cans. It is built from commonly available parts with open firmware and hardware, as an affordable alternative to closed systems such as Dusty Robotics and HP SitePrint. The full team design is in our [team report](https://ras4-f26-2028-team-1.github.io/RAS304-F26-team1.github.io/).

### My Contribution

I am responsible for the LiDAR subsystem: a standalone board with its own PIC18F57Q43 Curiosity Nano that reads a 360° time-of-flight LiDAR, reduces each scan to the obstacle and landmark data the robot needs to navigate, and sends it to the MASTER board over UART.

### Datasheet Pages

* [Individual Block Diagram](01-Block-Diagram/Block-Diagram.md)
* [Component Selection](02-Component-Selection/Component-Selection.md): LiDAR sensor, +5 V regulator and power source comparisons, final selections, pin table, and microcontroller configuration
* [BOM](03-BOM/BOM.md): every part on the board, with reference designators
* [Schematics](04-Schematic/Schematics.md): LiDAR board schematic (KiCad), PDF and project ZIP
* [Power Budget](05-Power-Budget/Power-Budget.md): +5 V rail current, regulator headroom, power sources, and battery life
* [PCB Design](06-PCB/PCB.md): two-layer board layout, 3D view, bare and finished board photos, design notes, KiCad project and Gerber files
* [Microcontroller Code](07-Microcontroller-Code/Microcontroller-Code.md): LiDAR board firmware, MPLAB X project package, PC console and MASTER-side code
* [Completed PCB](08-Completed-PCB/Completed-PCB.md): photos and video of the assembled, working board
* [Hardware V2.0](09-Hardware-V2/Hardware-V2.md): what I would change in a second version of the board, and why
* [Resources](10-Resources/Resources.md): final MPLAB X code project, KiCad project, Gerbers and other source files
