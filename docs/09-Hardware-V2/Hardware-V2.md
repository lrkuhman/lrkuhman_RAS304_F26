---
title: Hardware V2.0
---

## Overview

The first version of my LiDAR board works: it powers the D500, reads every scan with no CRC errors, and talks to the MASTER board in both directions (see [Completed PCB](../08-Completed-PCB/Completed-PCB.md)). Building, testing and integrating it showed three things I would change in a Version 2.0 of the hardware. They are listed below from most to least important, with the parts of the schematic each one affects.

![LiDAR subsystem schematic (version 1)](../04-Schematic/LiDAR_Subsystem_LK_Schematic.png)
**Figure 1:** Version 1 schematic. The changes below refer to its reference designators. Click the image to enlarge it.

## 1. Regulator heat (U2, LM7805)

**Problem:** The biggest issue on the board is how hot the 5 V regulator gets. A linear regulator turns all of the extra input voltage into heat: P = (V<sub>in</sub> − 5 V) × I. With the D500 spinning and the Nano running, the board draws about 350 mA, so the LM7805 gives off about 2.7 W from a fully charged 12.6 V pack. At the full budgeted load of 502.5 mA, that reaches 3.8 W ([Power Budget](../05-Power-Budget/Power-Budget.md)). Even with the TO-220 heatsink, U2 gets very hot in use, and that heat goes straight into the board and the parts around it. It also wastes battery: at 12.6 V in, more than half of the power taken from the pack becomes heat in U2 instead of running the LiDAR.

**V2.0 change:**

* Replace the LM7805 with a **switching (buck) regulator module that fits the same TO-220 footprint**, such as the Recom R-78E5.0-1.0 or the Murata OKI-78SR-5/1.5. These are about 85–90% efficient, so the heat drops from about 3 W to about 0.3 W, no heatsink is needed, and the battery lasts longer. Because the pinout matches the 7805, C1 and C3 stay where they are.
* If the course still requires a linear regulator, I would keep the LM7805 but move it to the board edge and away from other parts, give it a larger heatsink plus a large copper pour on both layers under the tab, and run the board from the lowest input voltage that still leaves the 7805's 2 V dropout (for example, a 9 V supply instead of 12.6 V, which cuts the heat by almost half).

## 2. Curiosity Nano footprint (U1)

**Problem:** The footprint I made for the Curiosity Nano wasn't a perfect match for the real board, so the Nano didn't seat cleanly in its headers.

**V2.0 change:** Build the footprint directly from Microchip's Curiosity Nano dimensions (pin pitch, row spacing and pin 1 position), or start from a footprint that has already been checked against a real board. Before ordering, print the layout at 1:1 scale (as in my [layout PDF](../06-PCB/PCB_Layout_LK.pdf)) and press the actual Nano and its header strips onto the paper to confirm every pin lines up.

## 3. LED resistor values (R1, R5, R6)

**Problem:** All three LEDs are much brighter than they need to be. The green power LED (D1) uses a 1 kΩ resistor (R1) and stays on all the time. The red debug and green LiDAR LEDs (D3, D4) use 330 Ω resistors (R5, R6), which give about 4 mA. That was so bright that I had to dim them in software, with a 16 kHz Timer2 interrupt running 32-step PWM at 6/32 brightness.

**V2.0 change:** Use higher resistor values: about 4.7–10 kΩ for R1 and about 1.5–2.2 kΩ for R5 and R6. Modern LEDs are clearly visible at well under 1 mA, so this also saves a few milliamps on the +5 V rail, and the firmware no longer needs the PWM interrupt. In V1, the regulator heatsink sits over R1, R5 and R6, so changing them means removing the heatsink. V2 would keep the LED resistors out from under the heatsink so they can be swapped easily.

## Summary

| # | Change | Parts | Benefit |
| --- | --- | --- | --- |
| 1 | Switching regulator (or better thermal design for the LM7805) | U2, heatsink, copper pour | About 3 W less heat, longer battery life |
| 2 | Verified Curiosity Nano footprint | U1 | The Nano seats correctly the first time |
| 3 | Higher-value LED resistors, moved out from under the heatsink | R1, R5, R6 | Normal brightness without software PWM |
