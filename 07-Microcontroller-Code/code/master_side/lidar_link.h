/* lidar_link.h - MASTER board side of the LiDAR board link (see lidar_link.c) */
#ifndef LIDAR_LINK_H
#define LIDAR_LINK_H

#include <stdint.h>

void    lidar_link_rx(uint8_t c, uint16_t now_ms);  /* call with every byte received from the LiDAR board */
uint8_t lidar_link_ok(uint16_t now_ms);             /* 1 = heard from the LiDAR board in the last second */
uint8_t lidar_obstacle(uint16_t now_ms);            /* 1 = obstacle (or link lost), 0 = clear */

#endif
