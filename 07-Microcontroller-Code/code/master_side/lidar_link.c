/*
 * lidar_link.c - MASTER board side of the LiDAR board link (OpenField, Team 101)
 * Drop this file and lidar_link.h into the MASTER board project.
 *
 * What the LiDAR board sends on the ribbon cable (its RB0 -> ribbon pin 2):
 *   9600 baud, 8N1, 3.3 V logic
 *   "1\n"  obstacle in front (also sent if the LiDAR itself stops working)
 *   "0\n"  path clear
 *   every 100 ms, and immediately when the value changes.
 * The MASTER may send '?' (ribbon pin 1) to get an answer right away. Optional.
 *
 * How to use it (no particular UART is assumed):
 *   - Every byte your LiDAR UART receives:   lidar_link_rx(byte, now_ms);
 *   - Anywhere in your Think step:            if (lidar_obstacle(now_ms)) { ... stop ... }
 *   - For the "lost board" LCD message:       if (!lidar_link_ok(now_ms)) { ... show "LIDAR LOST" ... }
 * now_ms is any free-running millisecond counter (uint16_t is enough).
 */
#include "lidar_link.h"

#define LIDAR_LOST_MS 1000u             /* PR-14: lost board detected within 1 s */

static uint8_t  value = 1;              /* start as "obstacle" until the board reports (safe start-up) */
static uint8_t  heard = 0;
static uint16_t last_ms;

void lidar_link_rx(uint8_t c, uint16_t now_ms)
{
    if (c == '0' || c == '1') {         /* ignore '\n' and anything else */
        value   = (uint8_t)(c - '0');
        heard   = 1;
        last_ms = now_ms;
    }
}

uint8_t lidar_link_ok(uint16_t now_ms)
{
    return (uint8_t)(heard && (uint16_t)(now_ms - last_ms) < LIDAR_LOST_MS);
}

uint8_t lidar_obstacle(uint16_t now_ms)
{
    if (!lidar_link_ok(now_ms)) return 1;   /* no news = treat as blocked */
    return value;
}
