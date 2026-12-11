/*
 * Motor Driver subsystem firmware - OpenField (Team 101), Mimi N.
 * Target : PIC18F57Q43 Curiosity Nano, XC8, no MCC needed
 * Driver : FAN8100N dual H-bridge, two DC gear motors
 *
 * WHAT IT DOES
 *   1. Starts with every motor output OFF.
 *   2. Flashes the status LED 3 times (300 ms on / 300 ms off).
 *   3. Runs the drive test once, every output 100% on (no PWM), LED blinking:
 *      both forward 3 s, both reverse 3 s, spin one way 2 s, spin the other
 *      way 2 s, 1 s stop between steps (set MOTOR_TEST_AT_BOOT to 0 to skip).
 *      If the motors are weak HERE, the cause is the motor power, not the
 *      MASTER signal: this test does not use the MASTER at all.
 *   4. Then follows the MASTER board (Owen C.):
 *        drive signal present  -> both motors FORWARD, status LED on
 *        anything else         -> all motor outputs OFF, status LED off
 *
 * MASTER SIGNAL (RC7, from MASTER RD3 through the team ribbon, plus GND)
 *   While the robot should drive, the MASTER toggles the line every 5 ms
 *   (100 Hz). The motors run only while that toggling keeps arriving: if the
 *   line sits still for 150 ms (MASTER says stop, cable unplugged, MASTER
 *   reset or crashed) the motors stop. A steady high OR low means STOP.
 *   RC7 uses the PIC's weak pull-up; the MASTER only pulls the line low, so
 *   the boards can run at different logic voltages.
 *   The MASTER drives only while printing AND the LiDAR says the path is clear.
 *
 * PINS (from the Motor Driver PCB)
 *   RA1 Motor A forward  (FAN8100N FORWARDA, pin 11)
 *   RA0 Motor A reverse  (FAN8100N REVERSEA, pin 12)
 *   RB0 Motor B forward  (FAN8100N FORWARDB, pin 2)
 *   RA2 Motor B reverse  (FAN8100N REVERSEB, pin 1)
 *   RF3 Status LED (D9)
 *   RC7 MASTER drive signal (input)
 *
 * SAFETY
 *   - All outputs are switched off before any output is switched on, and a
 *     10 ms dead time is inserted, so forward and reverse of one channel are
 *     never on together.
 *   - Outputs are off at power-up and whenever the MASTER signal is missing.
 */

#pragma config FEXTOSC = OFF            // no external crystal
#pragma config RSTOSC  = HFINTOSC_64MHZ // 64 MHz internal oscillator
#pragma config WDTE    = OFF            // watchdog off
#pragma config LVP     = ON             // low-voltage programming (Curiosity Nano)
#pragma config MVECEN  = OFF

#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 64000000UL

#define MOTOR_TEST_AT_BOOT  1           // 1 = run the 4-step motor test after power-up

#define A_FWD   LATAbits.LATA1
#define A_REV   LATAbits.LATA0
#define B_FWD   LATBbits.LATB0
#define B_REV   LATAbits.LATA2
#define LED     LATFbits.LATF3
#define MASTER  PORTCbits.RC7

#define SIGNAL_TIMEOUT_MS  150          // no toggle for this long = stop (rides over a missed edge)

static uint8_t driving;                 // 1 = motors forward

static void motors_off(void)
{
    A_FWD = 0; A_REV = 0; B_FWD = 0; B_REV = 0;
}

static void motors_forward(void)
{
    motors_off();
    __delay_ms(10);                     // dead time
    A_FWD = 1;
    B_FWD = 1;
}

// One drive step of the boot test: set the four outputs (100% on, no PWM),
// hold for 'secs' seconds with the LED blinking, then stop for 1 s.
static void drive_step(uint8_t af, uint8_t ar, uint8_t bf, uint8_t br, uint8_t secs)
{
    motors_off();
    __delay_ms(10);                     // dead time
    A_FWD = af; A_REV = ar; B_FWD = bf; B_REV = br;
    for (uint8_t i = 0; i < (uint8_t)(secs * 4); i++) {
        LED = (uint8_t)!LED;            // fast blink = test running
        __delay_ms(250);
    }
    motors_off();
    LED = 0;
    __delay_ms(1000);
}

void main(void)
{
    // Digital I/O
    ANSELA = 0x00;
    ANSELB = 0x00;
    ANSELCbits.ANSELC7 = 0;
    ANSELFbits.ANSELF3 = 0;

    // Motor outputs off first, then make them outputs
    motors_off();
    TRISAbits.TRISA0 = 0;
    TRISAbits.TRISA1 = 0;
    TRISAbits.TRISA2 = 0;
    TRISBbits.TRISB0 = 0;

    // Status LED
    LED = 0;
    TRISFbits.TRISF3 = 0;

    // MASTER signal input: weak pull-up, TTL levels (works with a 3.3 V or 5 V MASTER)
    TRISCbits.TRISC7 = 1;
    WPUCbits.WPUC7 = 1;
    INLVLCbits.INLVLC7 = 0;

    // Startup: 3 flashes
    for (uint8_t i = 0; i < 3; i++) {
        LED = 1; __delay_ms(300);
        LED = 0; __delay_ms(300);
    }

#if MOTOR_TEST_AT_BOOT
    //         A fwd A rev B fwd B rev  seconds
    drive_step(1,    0,    1,    0,     3);   // both FORWARD
    drive_step(0,    1,    0,    1,     3);   // both REVERSE
    drive_step(1,    0,    0,    1,     2);   // spin one way  (A fwd, B rev)
    drive_step(0,    1,    1,    0,     2);   // spin the other way
#endif

    // Follow the MASTER: drive only while the line keeps toggling
    uint8_t  last = MASTER;
    uint16_t still_ms = SIGNAL_TIMEOUT_MS;   // start stopped

    while (1) {
        __delay_ms(1);

        uint8_t now = MASTER;
        if (now != last) { last = now; still_ms = 0; }
        else if (still_ms < SIGNAL_TIMEOUT_MS) still_ms++;

        uint8_t want = (uint8_t)(still_ms < SIGNAL_TIMEOUT_MS);
        if (want && !driving)      { motors_forward(); driving = 1; LED = 1; }
        else if (!want && driving) { motors_off();     driving = 0; LED = 0; }
    }
}
