---
title: Component Selection
---

## Overview

This page compares candidate parts for every major block in my **LiDAR subsystem** of OpenField (Team 1, Group 101), the open-source line-marking robot. The LiDAR subsystem is a standalone board with its own PIC18F57Q43 Curiosity Nano. It reads a 360° ToF LiDAR, reduces the scan to the data the robot needs for navigation, and sends it to the MASTER board over UART (Connector 1, pins 1–2). See the [Individual Block Diagram](../01-Block-Diagram/Block-Diagram.md) for how the blocks connect.

The major components on this board are:

1. **LiDAR Subsystem – Ranging sensor (ToF LiDAR)**
2. **LiDAR Subsystem – +5 V voltage regulator** (the "5V step-down" block)
3. **LiDAR Subsystem – Power source** (the battery pack that feeds the regulator)

The PIC18F57Q43 Curiosity Nano was selected for us and is not compared here (it does appear in the [Power Budget](../05-Power-Budget/Power-Budget.md)).

### Design requirements that drive these choices

| Requirement | Why it matters for the LiDAR board |
| --- | --- |
| Works outdoors on grass, concrete and job sites | OpenField marks sports fields, floor plans and road markings, so the sensor must tolerate bright ambient light and dust |
| 360° obstacle and landmark detection out to several meters | The robot needs to see walls, stakes, cones and people around it, not just straight ahead |
| Interfaces directly with the PIC18F57Q43 | UART at a rate the 8-bit PIC can parse, 3.3 V logic so no level shifting is needed |
| Single +5 V supply from a linear regulator | Course requirement; keeps the board to one rail |
| Open-source friendly and commonly available | Core to the OpenField pitch against Dusty Robotics and HP SitePrint |
| Through-hole parts where practical | RAS 304 boards are hand-soldered |

---

## 1. LiDAR Subsystem – Ranging Sensor (ToF LiDAR)

| **Solution** | **Pros** | **Cons** |
| --- | --- | --- |
| <img src="https://cdn-shop.adafruit.com/970x728/4010-07.jpg" alt="RPLIDAR A1M8" width="220"><br>**Option 1.**<br>Slamtec RPLIDAR A1M8, 360° laser scanner<br>&#92;&#36;99.95/each<br>[RPLIDAR A1 at Adafruit](https://www.adafruit.com/product/4010)<br>[A1M8 datasheet](https://cdn-shop.adafruit.com/product-files/4010/4010_datasheet.pdf) | \* Full 360° scan at 2–10 Hz with 8,000 samples/s and 1° angular resolution, enough to map the area around the robot<br>\* 12 m range covers a typical room or a section of a field<br>\* Very large user base and open-source SDK, so example parsing code is easy to find<br>\* 3.3 V TTL UART at 115200 baud, which the PIC can read directly | \* Laser triangulation ranging; the datasheet only rates it for outdoor use without direct sunlight, which conflicts with our sports-field and road-marking use cases<br>\* Highest current draw of the options: 300–350 mA for the core plus about 100 mA for the motor, with a 500–600 mA start-up surge<br>\* Large and heavy for our 3D-printed body (98.5 mm wide, 170 g)<br>\* Exposed spinning head collects dust and debris on a job site<br>\* Operating range only 0–45 °C |
| <img src="https://www.waveshare.com/media/catalog/product/cache/1/image/800x800/9df78eab33525d08d6e5fb8d27136e95/d/5/d500-lidar-kit-1.jpg" alt="D500 LiDAR Kit" width="220"><br>**Option 2.**<br>Waveshare D500 LiDAR Kit (LDRobot STL-19P, successor to the LD19)<br>about &#92;&#36;50/each<br>[D500 / LD19-class LiDAR on Amazon](https://www.amazon.com/dp/B0GSTXW158)<br>[D500 wiki / protocol manual](https://www.waveshare.com/wiki/D500_LiDAR_Kit) | \* About half the price of the RPLIDAR A1 (about &#92;&#36;50 vs. &#92;&#36;99.95), which keeps the team inside its budget<br>\* Direct time-of-flight (DTOF) ranging rated for 60 klux ambient light, much better suited to outdoor work than triangulation<br>\* Full 360° at 10 Hz, 5,000 measurements/s, 0.03–12 m range<br>\* Single +5 V supply runs both the sensor and its motor (290 mA working current), so only one rail is needed<br>\* Streams data on its own over a 3.3 V UART (230400 baud, 8N1); no start command is needed, which keeps PIC firmware simple<br>\* Built-in motor speed control, with an optional PWM input if we want to set the speed ourselves<br>\* Compact (38.6 × 38.6 × 33.5 mm), fits on top of the robot body<br>\* Supported by open-source ROS / Python drivers | \* Transmit-only interface; the PIC cannot request status or change settings except motor speed<br>\* 230400 baud stream uses about 85% of the UART's capacity, so the PIC must parse it with an interrupt or DMA, not polling<br>\* Data is in a vendor packet format with a CRC that we have to implement in C<br>\* The older LD19 version of this sensor is already discontinued, so we should buy a spare early<br>\* 60 klux still falls short of full summer sun (~100 klux), so a small sun hood may be needed |
| <img src="https://www.waveshare.com/media/catalog/product/cache/1/image/800x800/9df78eab33525d08d6e5fb8d27136e95/t/f/tf-luna-lidar-range-sensor-1.jpg" alt="TF-Luna" width="200"><br><img src="https://cdn-shop.adafruit.com/970x728/169-06.jpg" alt="SG92R micro servo" width="140"><br>**Option 3 (custom).**<br>Sweeping scanner built from a Benewake TF-Luna single-point LiDAR on a TowerPro SG92R micro servo<br>&#92;&#36;30.99 + &#92;&#36;5.95 = about &#92;&#36;37<br>[TF-Luna at Waveshare](https://www.waveshare.com/tf-luna-lidar-range-sensor.htm) ([wiki](https://www.waveshare.com/wiki/TF-Luna_LiDAR_Range_Sensor))<br>[SG92R servo at Adafruit](https://www.adafruit.com/product/169) | \* Lowest cost of the options (about &#92;&#36;37)<br>\* TF-Luna is rated for 70 klux ambient light, indoors and outdoors<br>\* Low sensor current (70 mA average, 150 mA peak)<br>\* Fully open design; we control the scan pattern and can point the sensor where the robot needs it (e.g. ahead only)<br>\* The PIC can drive the servo with a standard 50 Hz PWM output | \* Covers about 180°, not 360°; the robot is blind behind itself<br>\* Very slow scan: at 250 readings/s and 0.1 s/60° the servo gives roughly one 180° sweep every 0.3–0.6 s with 2–3° spacing between points<br>\* Range drops to 2.5 m on dark (10%) surfaces such as asphalt<br>\* Servo gears wear out under continuous sweeping, and servo current spikes add noise to the +5 V rail<br>\* We must design and print a mount and calibrate the servo angle, which adds mechanical work and error |

**Choice:** Option 2: Waveshare D500 LiDAR Kit (LDRobot STL-19P)

**Rationale:** OpenField works outside, so sunlight tolerance is the deciding requirement. The RPLIDAR A1 uses triangulation and is only rated for use without direct sunlight. The D500 uses direct time-of-flight and is rated for 60 klux, while still giving the full 360° view that the custom servo scanner cannot. The D500 also draws less current than the A1 (290 mA vs. about 400 mA working and up to 600 mA at start-up), runs from the same +5 V rail as the Curiosity Nano, and outputs 3.3 V UART that connects straight to a PIC pin with no level shifter. Because it streams continuously without a start command, the PIC only needs a UART receive interrupt (or DMA) and a packet parser, which fits in the PIC18F57Q43's 8 KB of RAM (a 360-bin distance table is 720 bytes). It also comes with a published wiki and protocol manual, so there is real documentation to design against. Since the earlier LD19 has already been discontinued, the team should order a spare when we order the first unit.

---

## 2. LiDAR Subsystem – +5 V Voltage Regulator

The regulator takes the battery voltage down to the +5 V that powers the D500 and the Curiosity Nano's VBUS pin. The budgeted load is 502.5 mA including the 25% margin (see the [Power Budget](../05-Power-Budget/Power-Budget.md)).

| **Solution** | **Pros** | **Cons** |
| --- | --- | --- |
| <img src="https://cdn-shop.adafruit.com/970x728/2164-00.jpg" alt="L7805CV" width="200"><br>**Option 1.**<br>STMicroelectronics L7805CV, 5 V 1.5 A linear regulator (TO-220)<br>&#92;&#36;0.75/each<br>[7805 at Adafruit](https://www.adafruit.com/product/2164)<br>[L7805CV datasheet](https://cdn-shop.adafruit.com/product-files/2164/L7805CV.pdf) | \* Provided by the class, so it costs nothing, and it is in stock almost everywhere<br>\* 1.5 A rating gives three times the current we need<br>\* Through-hole TO-220 package is easy to solder and bolt to a heatsink<br>\* Low 6 mA quiescent current<br>\* Internal current limit and thermal shutdown | \* About 2 V dropout, so the input must stay above 7 V; it would not work if the team picks a 2S (7.4 V) pack<br>\* No reverse-battery protection; a backwards battery plug can destroy the regulator and the LiDAR<br>\* Like any linear regulator, it burns the extra voltage as heat (about 3.8 W at 12.6 V in), so it needs a heatsink |
| <img src="https://www.electrokit.com/upload/product/common/TO-220.jpg" alt="LM2940CT-5.0" width="200"><br>**Option 2.**<br>Texas Instruments LM2940CT-5.0/NOPB, 5 V 1 A low-dropout regulator (TO-220)<br>&#92;&#36;1.94/each<br>[LM2940CT-5.0 at DigiKey](https://www.digikey.com/en/products/detail/texas-instruments/LM2940CT-5-0-NOPB/32575)<br>[LM2940 product page and datasheet](https://www.ti.com/product/LM2940-N) | \* Low dropout (0.5 V typical, 1 V max at 1 A), so it works from any pack above 6 V: 2S or 3S LiPo, 9.6 V NiMH or 12 V lead-acid<br>\* Built-in reverse-battery protection, which protects the LiDAR from a backwards plug<br>\* 1 A rating is about twice the 502.5 mA we need<br>\* 26 V maximum input survives charger and motor-noise spikes<br>\* Same through-hole TO-220 footprint as the 7805 | \* Costs more than the 7805 (still under &#92;&#36;2)<br>\* Higher quiescent current (10–15 mA), which slightly shortens battery life<br>\* Needs a larger output capacitor (22 µF or more) for stability, per the datasheet<br>\* Still dissipates about 3.9 W at a full 3S pack and needs a heatsink |
| <img src="https://www.wiltronics.com.au/wp-content/uploads/images/components/to-220-transistor-3-lead-component-package.jpg" alt="TIP31C" width="200"><br>**Option 3 (custom).**<br>Discrete regulator: TIP31C NPN pass transistor driven by a 5.6 V zener (1N4734A) as an emitter follower<br>about &#92;&#36;1.50 in parts<br>[TIP31C at Wiltronics](https://www.wiltronics.com.au/product/5440/tip31c-npn-bipolar-transistor-to220/) (&#92;&#36;0.88 AUD)<br>[TIP31C datasheet (ST)](https://www.st.com/resource/en/datasheet/tip31c.pdf) | \* Very inexpensive parts we already understand from class<br>\* TIP31C handles 3 A, so it has plenty of headroom<br>\* Good learning exercise and fully "open" with no IC behavior to trust | \* Poor regulation: output is the zener voltage minus V<sub>BE</sub> (about 4.9 V), which drifts with load and temperature and can fall below the Nano's 4.4 V VBUS minimum<br>\* No current limit or thermal shutdown, so a short can destroy the transistor or the LiDAR<br>\* No reverse-battery protection<br>\* More parts, more board space and more solder joints to fail<br>\* Zener bias current is wasted all the time |

**Choice:** Option 1: 7805 5 V linear regulator (LM7805, provided by the class)

**Rationale:** The course requires a linear regulator, and the class provides LM7805s, so this one costs nothing. I first picked the LM2940 because the battery wasn't chosen yet and its low dropout would cover a 2S pack. Now that the team uses a 3S pack (9.0–12.6 V), the 7805's 7 V minimum input is never a problem, and the 9 V bench adapter works too. Its 1.5 A rating covers the 502.5 mA budget easily; the power budget still uses a conservative 1 A, which leaves 497.5 mA. The 7805 has no reverse-battery protection, but the barrel plug on J1 only fits one way. It also has the same TO-220 pinout as the LM2940 (input, ground, output), so the PCB did not change. The custom transistor regulator was rejected because it cannot hold 5 V within the Curiosity Nano's VBUS limits and has no protection.

**Thermal check:** With a fully charged 3S pack (12.6 V) and the budgeted 502.5 mA load, the regulator dissipates about (12.6 V − 5 V) × 0.5025 A + 12.6 V × 0.006 A ≈ 3.9 W. To keep the junction below 125 °C at a 45 °C ambient (a robot running outside in Arizona), the total junction-to-air resistance must be under about 20 °C/W. A bare TO-220 is far above that, so the regulator gets a bolt-on TO-220 heatsink rated at about 15 °C/W or better, with thermal compound. From the 9 V bench adapter, it drops to about 2.1 W.

---

## 3. LiDAR Subsystem – Power Source

The power source plugs into J1. It must stay above the 7805's 7 V minimum input and last at least 4 hours at 502.5 mA.

| **Solution** | **Pros** | **Cons** |
| --- | --- | --- |
| **Option 1.**<br>9 V DC wall adapter, 1 A, 2.1 mm barrel plug | \* Steady 9 V with nothing to charge or replace<br>\* Lowest regulator heat of the three (about 2.0 W)<br>\* Plugs straight into J1 | \* Needs a wall outlet, so the robot cannot drive anywhere<br>\* Useful only for bench testing |
| **Option 2.**<br>3S Li-ion pack: three POWOBEST 3000 mAh 18650 cells in single-cell holders, wired in series, charged with HiLetgo TP4056 USB-C modules | \* 9.0 to 12.6 V over the whole discharge, always above the 7805's 7 V minimum<br>\* 3000 mAh gives about 6.0 hours at 502.5 mA, well over the 4-hour requirement<br>\* Light and compact for a mobile robot<br>\* Cells are cheap, common, and replaceable one at a time<br>\* Charges from any USB-C supply with low-cost TP4056 modules | \* Most regulator heat at full charge (about 3.8 W), so the heatsink is required<br>\* Cells must be removed from the series holders to charge them one at a time<br>\* Lithium-ion cells need care: no crushing, over-charging, or over-discharging |
| **Option 3.**<br>8 × AA NiMH pack (9.6 V nominal, about 2000 mAh) | \* NiMH is a forgiving chemistry that is hard to damage<br>\* AA cells and chargers are easy to find | \* About 2000 mAh gives only about 4.0 hours, right at the requirement with no margin<br>\* Eight cells are heavier and bulkier than three 18650s<br>\* Voltage sags more under load |

**Choice:** Option 2: 3S Li-ion pack (three POWOBEST 3000 mAh 18650 cells in series)

**Rationale:** The robot has to drive on its own, so the wall adapter is only for bench testing. The 3S pack lasts longer than the NiMH pack (about 6 hours vs. 4) and is lighter. Its extra regulator heat is handled by the heatsink.

---

## Final Selections Summary

| Block | Part | Unit cost | Supplier |
| --- | --- | --- | --- |
| **LiDAR Subsystem – Ranging sensor** | Waveshare D500 LiDAR Kit (LDRobot STL-19P) | about &#92;&#36;50 | [Amazon](https://www.amazon.com/dp/B0GSTXW158) |
| **LiDAR Subsystem – +5 V regulator** | LM7805 + TO-220 heatsink | Provided by the class | Class stock |
| **LiDAR Subsystem – Power source** | 3 × POWOBEST 3000 mAh 18650 cells in series, single-cell holders, TP4056 USB-C chargers | See [BOM](../03-BOM/BOM.md) | Amazon |
| Microcontroller (selected for us) | Microchip PIC18F57Q43 Curiosity Nano (DM164150) | — | — |

*Prices were checked on October 19, 2026 and do not include shipping.*

## Pin Table

Pin assignments for the Curiosity Nano, matching the [schematic](../04-Schematic/Schematics.md). UARTs are routed with PPS, and VTG stays at 3.3 V to match the D500.

| Signal | PIC18F57Q43 pin | Peripheral | Direction | Connects to |
| --- | --- | --- | --- | --- |
| LiDAR data | RC7 | UART1 RX (PPS) | Input | D500 pin 1 (Tx), through JP3 |
| LiDAR motor speed (not used) | RC6 | GPIO, high-impedance input | Input | D500 pin 2 (PWM) through R2. Left unconnected (floating), so the D500 uses its internal 10 Hz speed control |
| Team bus TX | RB0 | UART2 TX (PPS) | Output | Ribbon (J3) pin 2 → MASTER RX |
| Team bus RX | RB1 | UART2 RX (PPS) | Input | Ribbon (J3) pin 1 ← MASTER TX, with 10 k pull-up R4 |
| Debug LED | RD0 | GPIO (software PWM) | Output | Red LED D3 (on while reporting an obstacle) |
| Status LED | RD1 | GPIO (software PWM) | Output | Green LED D4 (flickers on LiDAR data) |
| Pushbutton | RA4 | GPIO, Schmitt-trigger input | Input | SW1 (active-low, RC debounced) |
| Debug serial TX / RX | RF0 / RF1 | UART5 (PPS) to the on-board debugger | Output / Input | USB virtual COM port (development only) |
| Spare | RA0–RA3, RA5, RC2–RC4, RD2–RD7, RE0–RE1 | GPIO / ADC / I²C / SPI | — | Expansion headers J4 and J5 |
| +5 V | VBUS | Power in | — | LM7805 output, through D2 and JP1 |
| Ground | GND | — | — | Battery ground, D500 pin 3, ribbon pin 8 |

## Microcontroller Configuration (MCC)

Peripheral settings for the final firmware (v4, [main.c](../07-Microcontroller-Code/code/main.c)). The code sets the registers directly instead of using MCC-generated files, so this table lists every module and pin the final code uses.

| Module | Setting | Value |
| --- | --- | --- |
| **System clock** | Oscillator | HFINTOSC, 64 MHz (no external crystal) |
| | Watchdog timer | Off |
| | Programming | Low-voltage programming on (Curiosity Nano) |
| | Interrupts | Single interrupt routine (vector table off, MVECEN = OFF) |
| **UART1 (LiDAR)** | Mode | Asynchronous 8-bit, receive only, 8N1, receive interrupt into a ring buffer |
| | Baud rate | 230400 (U1BRG = 68, BRGS = 1 → 231,884 baud, +0.6% error) |
| | Pins | RX ← RC7 (U1RXPPS) |
| **UART2 (team link to the MASTER)** | Mode | Asynchronous 8-bit, transmit and receive, 8N1 |
| | Baud rate | 9600 default (U2BRG = 1666, BRGS = 1 → 9598 baud, −0.02% error). 19200, 38400, 57600 or 115200 can be picked in the console. |
| | Pins | TX → RB0 (RB0PPS), RX ← RB1 (U2RXPPS) |
| **UART5 (PC link, development and tuning)** | Mode | Asynchronous 8-bit, transmit and receive, 230400 baud, through the on-board debugger's USB serial port |
| | Pins | TX → RF0, RX ← RF1 |
| **Timer0** | Use | 1 ms system tick (timeouts, report period, button timing) |
| **Timer2** | Use | 16 kHz interrupt for the 32-step software PWM that dims both LEDs (500 Hz PWM, default brightness 6 of 32) |
| **NVM (data EEPROM)** | Use | Stores the 31-byte settings block with a CRC at 0x380000, so settings survive power-off |
| **GPIO** | Outputs | RD0 (red debug LED), RD1 (green LiDAR LED) |
| | Inputs | RA4 (button, Schmitt-trigger input level), RC6 (LiDAR PWM, left high-impedance) |
| | Analog | Disabled (ANSEL = 0) on every pin used above |
