/*
 * motor_link.h - MASTER -> Motor Driver board (Mimi N.) drive signal
 * Written by Landon Kuhman for the OpenField MASTER board (Owen C.).
 *
 * Wiring: MASTER RD3  ->  Motor board RC7 (through the team ribbon), plus GND.
 *
 * Signal: while the robot should drive, RD3 toggles every 5 ms (a 100 Hz
 * square wave). When it should stop, RD3 stays still. The motor board only
 * drives while it keeps seeing the toggling, so a loose cable, a reset or a
 * crashed MASTER all stop the motors (fail-safe).
 *
 * RD3 is open-drain: it only pulls the line low and the motor board's weak
 * pull-up makes the high, so the two boards can run at 3.3 V or 5 V.
 *
 * Use:
 *   MOTOR_Initialize();            // after LIDAR_Initialize() (shares its 1 ms timer)
 *   MOTOR_Run(1 or 0);             // call every pass of the main loop
 * MOTOR_Run(1) must keep being called: if it is not called for 300 ms the
 * signal stops by itself.
 */
#ifndef MOTOR_LINK_H
#define MOTOR_LINK_H

#include <stdint.h>

void    MOTOR_Initialize(void);
void    MOTOR_Run(uint8_t run);      // 1 = drive forward, 0 = stop
uint8_t MOTOR_Running(void);         // 1 = drive signal is being sent
void    MOTOR_Tick(uint16_t ms);     // called from the 1 ms timer interrupt (lidar_rx.c)

#endif
