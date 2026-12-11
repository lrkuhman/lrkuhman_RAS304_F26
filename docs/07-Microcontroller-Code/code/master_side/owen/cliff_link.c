/*
 * cliff_link.c - Cliff board signal on RF0 (input, weak pull-up, 5 ms debounce).
 * See cliff_link.h.
 */
#include <xc.h>
#include "cliff_link.h"

static volatile uint8_t accepted = 1;    // 1 = cliff / no board (fail-safe until proven clear)
static uint8_t last_raw = 1;
static uint8_t same_ms;

void CLIFF_Tick(uint16_t ms)             // every 1 ms, from the timer interrupt
{
    (void)ms;
    uint8_t raw = (uint8_t)PORTFbits.RF0;
    if (raw == last_raw) {
        if (same_ms < 255) same_ms++;
        if (same_ms >= 5) accepted = raw;
    } else {
        last_raw = raw;
        same_ms = 0;
    }
}

void CLIFF_Initialize(void)
{
    ANSELFbits.ANSELF0 = 0;
    RF0PPS = 0x00;                       // plain I/O pin
    TRISFbits.TRISF0 = 1;                // input
    WPUFbits.WPUF0 = 1;                  // unplugged / unpowered board reads HIGH = stop
    INLVLFbits.INLVLF0 = 0;              // TTL input levels
}

uint8_t CLIFF_Stop(void)
{
#if CLIFF_ENABLED
    return accepted;
#else
    return 0;
#endif
}

const char *CLIFF_StatusText(void)
{
#if CLIFF_ENABLED
    return accepted ? "CLF" : "C--";
#else
    return "C  ";
#endif
}
