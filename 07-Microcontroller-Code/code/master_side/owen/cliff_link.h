/*
 * cliff_link.h - Cliff board (Jaedyn H.) -> MASTER signal
 * Written by Landon Kuhman for the OpenField MASTER board (Owen C.).
 *
 * Wiring:
 *   Cliff RD2 (J2 pin 1)  ->  MASTER RF0
 *   Cliff J2 pin 8 (GND)  --  MASTER GND
 * One wire, one direction: the Cliff board sends, the MASTER only listens.
 * Both Curiosity Nanos run at 5 V logic.
 *
 * Signal (a plain digital level, no UART):
 *     RD2 = HIGH  ->  cliff detected on the left or right (STOP)
 *     RD2 = LOW   ->  both sensors see floor (clear)
 * The MASTER's RF0 has its weak pull-up on, so a board that is unplugged,
 * powered off or still starting up reads HIGH = stop (fail-safe). The input
 * must hold the same level for 5 ms before the MASTER believes it.
 *
 * Use:
 *   CLIFF_Initialize();       // after LIDAR_Initialize() (shares its 1 ms timer)
 *   if (CLIFF_Stop()) { stop the motors and the spray }
 *
 * CLIFF_ENABLED = 0 ignores the signal completely (bench tests without the
 * Cliff board).
 */
#ifndef CLIFF_LINK_H
#define CLIFF_LINK_H

#include <stdint.h>

#define CLIFF_ENABLED  1          // 0 = ignore the cliff signal (CLIFF_Stop() always 0)

void        CLIFF_Initialize(void);
uint8_t     CLIFF_Stop(void);         // 1 = cliff (or no cliff board): the robot must stop
const char *CLIFF_StatusText(void);   // 3 characters: "C--" clear, "CLF" cliff / no signal, "C  " disabled
void        CLIFF_Tick(uint16_t ms);  // from the 1 ms timer interrupt (lidar_rx.c)

#endif
