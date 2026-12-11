/*
 * spray_link.h - MASTER -> Spray board (Tony / Thanh H.) link
 * Written by Landon Kuhman for the OpenField MASTER board (Owen C.).
 *
 * Wiring (Owen's "Landon_UART1" header, free since the LiDAR moved to RD1/RD2):
 *   MASTER RC5 (UART1 TX)  ->  Spray J2 pin 7 (Spray RX, RC3)
 *   MASTER RC4 (UART1 RX)  <-  Spray J2 pin 5 (Spray TX, RC2)   (optional: status replies)
 *   MASTER GND             --  Spray J2 pin 8 (GND)
 * RC5 is open-drain (the spray board pulls its RC3 up to 3.3 V), so this works
 * with the MASTER at 5 V and the spray board at 3.3 V.
 *
 * Protocol: UART, 9600 baud, 8N1 (same as the Spray board's PuTTY interface)
 *   MASTER -> Spray:  '1' = spray ON, '0' = spray OFF, '?' = ask for status
 *   While spraying, the MASTER repeats '1' every 200 ms. The Spray board turns
 *   off if no '1' arrives for 1 s (loose cable, MASTER reset) - fail-safe.
 *   '0' is sent 3 times (100 ms apart) when the spray should stop.
 *   Spray -> MASTER:  its text status lines ("... Spray ON ...", "... Spray OFF ...",
 *   "Status: spraying ...", "Status: idle ..."), used to show what the board reports.
 *
 * Use:
 *   SPRAY_Initialize();     // after LIDAR_Initialize() (shares its 1 ms timer)
 *   SPRAY_Set(1 or 0);      // call every pass of the main loop. If SPRAY_Set(1)
 *                           // stops being called for 300 ms, the spray turns off.
 */
#ifndef SPRAY_LINK_H
#define SPRAY_LINK_H

#include <stdint.h>

#define SPRAY_REPORT_NONE  0     // no reply from the Spray board yet / for 2 s
#define SPRAY_REPORT_OFF   1     // Spray board says it is off / idle
#define SPRAY_REPORT_ON    2     // Spray board says it is spraying

void    SPRAY_Initialize(void);
void    SPRAY_Set(uint8_t on);           // 1 = spray, 0 = stop
uint8_t SPRAY_Commanded(void);           // 1 = MASTER is asking for spray
uint8_t SPRAY_Report(void);              // SPRAY_REPORT_x: what the Spray board says
void    SPRAY_Tick(uint16_t ms);         // from the 1 ms timer interrupt (lidar_rx.c)
void    SPRAY_RxInterrupt(void);         // from the interrupt routine (lidar_rx.c)

#endif
