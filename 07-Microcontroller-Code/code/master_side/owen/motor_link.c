/*
 * motor_link.c - MASTER -> Motor Driver board drive signal on RD3.
 * See motor_link.h.
 */
#include <xc.h>
#include "motor_link.h"
#include "lidar_rx.h"

static volatile uint8_t  run_req;        // main loop wants the motors on
static volatile uint16_t run_req_ms;     // when MOTOR_Run(1) was last called
static volatile uint8_t  sending;        // drive signal active
static uint8_t           half;           // ms counter inside one 5 ms half-period

void MOTOR_Initialize(void)
{
    ANSELDbits.ANSELD3 = 0;
    ODCONDbits.ODCD3 = 1;                // open-drain
    LATDbits.LATD3 = 1;                  // released (pulled high by the motor board)
    TRISDbits.TRISD3 = 0;
    RD3PPS = 0x00;                       // plain I/O pin
}

void MOTOR_Run(uint8_t run)
{
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;
    run_req = run ? 1 : 0;
    run_req_ms = LIDAR_Millis();
    INTCON0bits.GIE = gie;
}

uint8_t MOTOR_Running(void)
{
    return sending;
}

void MOTOR_Tick(uint16_t ms)             // every 1 ms, from the timer interrupt
{
    sending = (uint8_t)(run_req && (uint16_t)(ms - run_req_ms) < 300u);
    if (!sending) {
        LATDbits.LATD3 = 1;              // still line = motors stop
        half = 0;
        return;
    }
    if (++half >= 5) {                   // toggle every 5 ms = 100 Hz
        half = 0;
        LATDbits.LATD3 = (uint8_t)!LATDbits.LATD3;
    }
}
