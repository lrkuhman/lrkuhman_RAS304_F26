/*
 * Motor loop test - Mimi N. motor board (PIC18F57Q43 Curiosity Nano)
 * Based on Mimi's own test code: same pins, outputs simply ON (full speed).
 * No MASTER signal is used. Repeats forever:
 *
 *   Motor 1 forward   2 s   (LED on)
 *   stop              1 s
 *   Motor 2 forward   2 s   (LED on)
 *   stop              1 s
 *   Both forward      3 s   (LED on)
 *   stop              1 s
 *   Both reverse      3 s   (LED blinking)
 *   stop              2 s
 *
 * Pins: RA1 = Motor 1 forward, RA0 = Motor 1 reverse,
 *       RB0 = Motor 2 forward, RA2 = Motor 2 reverse, RF3 = LED
 */

#pragma config FEXTOSC = OFF
#pragma config RSTOSC  = HFINTOSC_64MHZ
#pragma config WDTE    = OFF
#pragma config LVP     = ON
#pragma config MVECEN  = OFF

#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 64000000UL

static void all_off(void)
{
    LATAbits.LATA0 = 0;     // Motor 1 reverse
    LATAbits.LATA1 = 0;     // Motor 1 forward
    LATAbits.LATA2 = 0;     // Motor 2 reverse
    LATBbits.LATB0 = 0;     // Motor 2 forward
}

static void wait_s(uint8_t s, uint8_t blink)
{
    for (uint8_t i = 0; i < (uint8_t)(s * 4); i++) {
        if (blink) LATFbits.LATF3 = (uint8_t)!LATFbits.LATF3;
        __delay_ms(250);
    }
}

static void stop(uint8_t s)
{
    all_off();
    LATFbits.LATF3 = 0;
    wait_s(s, 0);
}

void main(void)
{
    // Disable analog mode
    ANSELA = 0x00;
    ANSELB = 0x00;
    ANSELFbits.ANSELF3 = 0;

    // Motor pins: off first, then outputs
    all_off();
    TRISAbits.TRISA0 = 0;
    TRISAbits.TRISA1 = 0;
    TRISAbits.TRISA2 = 0;
    TRISBbits.TRISB0 = 0;

    // Status LED
    LATFbits.LATF3 = 0;
    TRISFbits.TRISF3 = 0;

    stop(1);

    while (1)
    {
        // Motor 1 forward
        LATAbits.LATA1 = 1; LATFbits.LATF3 = 1;
        wait_s(2, 0);
        stop(1);

        // Motor 2 forward
        LATBbits.LATB0 = 1; LATFbits.LATF3 = 1;
        wait_s(2, 0);
        stop(1);

        // Both forward
        LATAbits.LATA1 = 1; LATBbits.LATB0 = 1; LATFbits.LATF3 = 1;
        wait_s(3, 0);
        stop(1);

        // Both reverse
        LATAbits.LATA0 = 1; LATAbits.LATA2 = 1;
        wait_s(3, 1);
        stop(2);
    }
}
