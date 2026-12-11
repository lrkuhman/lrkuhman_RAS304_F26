/*
 * lidar_rx.h - LiDAR board link for the OpenField MASTER board (Owen C.)
 * Written by Landon Kuhman (LiDAR subsystem) to match the MASTER schematic:
 *
 *   MASTER RD1 / RD2  <-> LiDAR J3 pin 2 (LiDAR TX, RB0) and J3 pin 1 (LiDAR RX, RB1)
 *   GND                -  LiDAR J3 pin 8
 *   The receiver listens on RD1; if no messages arrive for 1.5 s it switches
 *   to RD2 (and back), so the two wires can go either way round. Once
 *   messages arrive, the OTHER pin becomes the MASTER's TX to the LiDAR board
 *   (it stays an input until then, so the two TX lines never fight).
 *
 * Link: UART2, 9600 baud, 8N1, 3.3 V.
 * The LiDAR board sends one line every 100 ms, and immediately whenever the
 * obstacle flag changes:
 *
 *     "F,DDDD,RRRR\n"  F    = 1 obstacle (stop) / 0 path clear
 *                      DDDD = closest point in front of the robot, mm,
 *                             always 4 digits, 9999 = nothing in front
 *                      RRRR = the LiDAR board's detection range, mm
 *     e.g. "1,0466,0500\n" = obstacle 466 mm away, range 500 mm
 *
 * Commands to the LiDAR board (LIDAR_Send):
 *     'T'  LED test: its red LED 0.5 s, green 0.5 s, both 1 s
 *     '+'  next longer detection range preset   (300/500/800/1200 mm)
 *     '-'  next shorter detection range preset
 *
 * If no valid line arrives for 1 s the board is "lost" (requirement PR-14),
 * and LIDAR_Obstacle() returns 1 so the robot stops.
 *
 * Uses: UART2, Timer0, pins RD1/RD2, and the (single) interrupt routine.
 * This project has MVECEN = OFF and no other interrupt routine, so
 * lidar_rx.c defines it. If you add another interrupt source later, call
 * LIDAR_InterruptHandler() from your own routine and delete the one in
 * lidar_rx.c.
 *
 * Use:
 *   SYSTEM_Initialize();
 *   LIDAR_Initialize();               // turns on global interrupts
 *   ...
 *   if (LIDAR_Obstacle()) { stop the motors }
 *   uint16_t mm = LIDAR_DistanceMM(); // closest point ahead, 9999 = none
 *   LCD_Print(LIDAR_StatusText());    // e.g. "LIDAR:OBSTACLE 466mm", 20 characters
 */
#ifndef LIDAR_RX_H
#define LIDAR_RX_H

#include <stdint.h>

#define LIDAR_LOST      0       // no valid message for LIDAR_TIMEOUT_MS
#define LIDAR_CLEAR     1
#define LIDAR_OBSTACLE  2

#define LIDAR_TIMEOUT_MS 1000u  // PR-14: lost board detected within 1 s
#define LIDAR_NO_POINT   9999u  // distance when nothing is in front (or board lost)

void        LIDAR_Initialize(void);
uint8_t     LIDAR_State(void);       // LIDAR_LOST / LIDAR_CLEAR / LIDAR_OBSTACLE
uint8_t     LIDAR_Obstacle(void);    // 1 = stop (obstacle OR board lost), 0 = path clear
uint16_t    LIDAR_DistanceMM(void);  // closest point in front, mm (LIDAR_NO_POINT = none / lost)
uint16_t    LIDAR_RangeMM(void);     // LiDAR board's detection range, mm (0 = unknown / lost)
uint8_t     LIDAR_Send(uint8_t c);   // send a command ('T', '+', '-'); 1 = sent, 0 = no link
const char *LIDAR_StatusText(void);  // 20-character line for the LCD
uint16_t    LIDAR_MessageCount(void);// valid messages received since power-up (wraps at 65535)
uint16_t    LIDAR_AgeMs(void);       // ms since the last valid message (0xFFFF = never)
uint8_t     LIDAR_RxPin(void);       // receive pin in use: 1 = RD1, 2 = RD2
uint16_t    LIDAR_RawCount(void);    // all bytes received, valid or not
uint8_t     LIDAR_PinLevel(uint8_t pin); // level of RD1 (1) or RD2 (2): 1 = high
uint16_t    LIDAR_Millis(void);      // 1 ms counter (free to use for other timing)
void        LIDAR_InterruptHandler(void);

#endif
