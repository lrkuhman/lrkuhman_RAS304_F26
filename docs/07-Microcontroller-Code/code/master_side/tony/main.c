/*
 * OpenField Spray Subsystem - Team 101
 * Firmware for the PIC18F57Q43 Curiosity Nano (MPLAB X + XC8)
 *
 * What this board does
 * --------------------
 *   - Press SW1 to start spraying, press it again to stop.
 *   - The motor ramps up gently (soft start ~0.3 s) and is capped so the
 *     3-6 V motor never sees more than ~5-6 V on average.
 *   - Every time the spray starts or stops, the board prints a short,
 *     human-readable status line over UART. Open PuTTY on the laptop and
 *     you can watch it live. The same text also goes out on J2, so the
 *     team's Master board will receive it later without code changes.
 *   - You can also type in PuTTY:  1 = spray ON,  0 = spray OFF,
 *     ? = show the current status.
 *
 * Master link (Owen's MASTER board, added by Landon K.)
 * ------------------------------------------------------
 *   With UART_RX_FROM_MASTER = 1 the board takes the same 1 / 0 / ? commands
 *   from the Master on J2 pin 7 instead of from PuTTY (PuTTY still shows
 *   every status line). Wiring: Master RC5 -> J2 pin 7, J2 pin 5 -> Master
 *   RC4, J2 pin 8 -> Master GND. Both boards run at 5 V (VTG from the LM7805s).
 *   While the Master wants spray it repeats '1' every 200 ms. If no '1'
 *   arrives for 1 s (cable pulled, Master reset) the spray turns off by
 *   itself, so the board can never be left spraying (PR-12).
 *
 * Pin map
 * -------
 *   RB3 = SPRAY_GPIO -> JP1 -> R4 -> gate of Q1 (low-side MOSFET, motor on J5)
 *   RD5 = BTN_N      -> SW1, active low, hardware debounce (R7/C6/R9)
 *   RD6 = DBG_LED    -> R8 -> D3 (green, lit while spraying)
 *   RF0 = UART1 TX   -> Curiosity Nano USB virtual COM port (to the laptop)
 *   RF1 = UART1 RX   <- Curiosity Nano USB virtual COM port (from the laptop)
 *   RC2 = UART1 TX   -> J2 pin 5 (to the Master board, same text as PuTTY)
 *   RC3 = J2 pin 7   (RX from the Master - not used yet, see UART_RX_FROM_MASTER)
 *
 * UART settings: 9600 baud, 8 data bits, no parity, 1 stop bit (9600 8N1).
 *
 * Software PWM runs at ~1 kHz because the 1N4007 flyback diode is too slow
 * for 20 kHz. Text is sent one or two bytes at a time between PWM periods,
 * so printing never makes the motor stutter.
 */

#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINTOSC_64MHZ
#pragma config CLKOUTEN = OFF
#pragma config MCLRE = EXTMCLR
#pragma config WDTE = OFF
#pragma config LVP = ON
#pragma config XINST = OFF

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

#define _XTAL_FREQ 64000000UL

/* Set to the supply voltage on J1: 9 V -> 60 %, 12 V -> 45 % */
#define VIN_IS_12V   0
#if VIN_IS_12V
#define DUTY_MAX     45
#else
#define DUTY_MAX     60
#endif

#define RAMP_PERIODS 5      /* +1 % duty every 5 ms -> 0..60 % in ~0.3 s */

/*
 * Where incoming commands come from:
 *   0 = from the laptop (PuTTY, via the Nano's USB port)   <- use this now
 *   1 = from the Master board on J2 pin 7 (RC3)            <- for the team demo
 * Outgoing text always goes to BOTH the laptop and J2.
 */
#define UART_RX_FROM_MASTER  1

/* Master mode only: spray started by the Master stops if its '1' repeats
   stop arriving for this long (the Master sends one every 200 ms) */
#define MASTER_TIMEOUT_MS    1000

#define MOTOR_LAT    LATBbits.LATB3
#define LED_LAT      LATDbits.LATD6
#define BTN_PORT     PORTDbits.RD5

/* ------------------------------------------------------------------ */
/*  UART: a small send queue so printing never blocks the motor PWM    */
/* ------------------------------------------------------------------ */

static char    txQueue[256];
static uint8_t txHead = 0;      /* next free slot (wraps at 256 by itself) */
static uint8_t txTail = 0;      /* next byte to send */

static void uart_init(void)
{
    /* RF0, RF1, RC2, RC3 are digital pins */
    ANSELFbits.ANSELF0 = 0;
    ANSELFbits.ANSELF1 = 0;
    ANSELCbits.ANSELC2 = 0;
    ANSELCbits.ANSELC3 = 0;

    /* TX pins are outputs, RX pins are inputs */
    TRISFbits.TRISF0 = 0;
    TRISCbits.TRISC2 = 0;
    TRISFbits.TRISF1 = 1;
    TRISCbits.TRISC3 = 1;
    LATFbits.LATF0 = 1;         /* UART line idles high */
    LATCbits.LATC2 = 1;

    /* Route UART1 TX to both the laptop (RF0) and J2 (RC2) */
    RF0PPS = 0x20;              /* 0x20 = U1TX */
    RC2PPS = 0x20;

    /* Pick where UART1 listens: RF1 (laptop) or RC3 (Master) */
#if UART_RX_FROM_MASTER
    U1RXPPS = 0x13;             /* RC3 = port C (2), pin 3 -> 0b010_011 */
    WPUCbits.WPUC3 = 1;         /* idle high when the Master is unplugged */
    INLVLCbits.INLVLC3 = 0;     /* TTL input level: reads a 3.3 V or 5 V Master TX */
#else
    U1RXPPS = 0x29;             /* RF1 = port F (5), pin 1 -> 0b101_001 */
#endif

    /* 9600 baud at 64 MHz, normal speed (16x): 64e6 / (16 * 9600) - 1 = 416 */
    U1BRGH = 0x01;
    U1BRGL = 0xA0;

    U1CON0bits.BRGS = 0;        /* 16x baud clock */
    U1CON0bits.MODE = 0b0000;   /* asynchronous 8-bit */
    U1CON0bits.TXEN = 1;
    U1CON0bits.RXEN = 1;
    U1CON1bits.ON   = 1;
}

/* Put text in the queue. If the queue is full, extra text is dropped. */
static void say(const char *text)
{
    while (*text) {
        uint8_t next = (uint8_t)(txHead + 1);
        if (next == txTail) {
            return;             /* queue full */
        }
        txQueue[txHead] = *text++;
        txHead = next;
    }
}

/* Print a whole number, e.g. 42 */
static void say_number(uint16_t value)
{
    char digits[6];
    uint8_t n = 0;
    do {
        digits[n++] = (char)('0' + (value % 10));
        value /= 10;
    } while (value && n < sizeof digits);

    char text[7];
    uint8_t i = 0;
    while (n) {
        text[i++] = digits[--n];
    }
    text[i] = '\0';
    say(text);
}

/* Print a time in milliseconds as seconds with one decimal, e.g. "4.2" */
static void say_seconds(uint32_t ms)
{
    uint32_t tenths = ms / 100;
    say_number((uint16_t)(tenths / 10));
    char dot[3] = { '.', (char)('0' + (tenths % 10)), '\0' };
    say(dot);
}

/* Hand waiting bytes to the UART while its hardware buffer has room */
static void uart_send_some(void)
{
    while (txTail != txHead && !U1FIFObits.TXBF) {
        U1TXB = txQueue[txTail++];
    }
}

/* Return the next received character, or 0 if nothing arrived */
static char uart_read(void)
{
    if (U1ERRIRbits.RXFOIF) {   /* receive overflow: clear it and carry on */
        U1ERRIRbits.RXFOIF = 0;
    }
    if (U1FIFObits.RXBE) {
        return 0;               /* receive buffer empty */
    }
    return (char)U1RXB;
}

/* ------------------------------------------------------------------ */
/*  Motor                                                              */
/* ------------------------------------------------------------------ */

/* One PWM period: 100 steps x 10 us = ~1 ms (~1 kHz) */
static void pwm_period(uint8_t duty)
{
    for (uint8_t i = 0; i < 100; i++) {
        MOTOR_LAT = (i < duty) ? 1 : 0;
        __delay_us(10);
    }
}

/* ------------------------------------------------------------------ */
/*  Status messages                                                    */
/* ------------------------------------------------------------------ */

static uint16_t sprayCount = 0;

static void say_spray_tag(void)
{
    say("[Spray #");
    say_number(sprayCount);
    say("] ");
}

static void announce_on(const char *who)
{
    sprayCount++;
    say_spray_tag();
    say("Spray ON  - started by ");
    say(who);
    say(", motor ramping up...\r\n");
}

static void announce_full_speed(void)
{
    say_spray_tag();
    say("Motor at full spray power (");
    say_number(DUTY_MAX);
    say("%).\r\n");
}

static void announce_off(const char *who, uint32_t sprayedMs)
{
    say_spray_tag();
    say("Spray OFF - stopped by ");
    say(who);
    say(" after about ");
    say_seconds(sprayedMs);
    say(" s.\r\n");
}

static void announce_status(bool motorOn, uint8_t duty)
{
    if (motorOn) {
        say("Status: spraying right now (power ");
        say_number(duty);
        say("%).\r\n");
    } else {
        say("Status: idle, not spraying. Sprays so far: ");
        say_number(sprayCount);
        say(".\r\n");
    }
}

static void announce_ready(void)
{
    say("\r\n");
    say("========================================\r\n");
    say(" OpenField Spray - Team 101\r\n");
    say(" Spray board is ready.\r\n");
    say(" Press SW1, or type 1 = ON, 0 = OFF, ? = status\r\n");
    say("========================================\r\n");
}

/* ------------------------------------------------------------------ */

void main(void)
{
    /* Digital I/O on ports B and D */
    ANSELB = 0x00;
    ANSELD = 0x00;

    TRISBbits.TRISB3 = 0;   /* motor gate: output */
    MOTOR_LAT = 0;

    TRISDbits.TRISD6 = 0;   /* debug LED: output */
    LED_LAT = 0;

    TRISDbits.TRISD5 = 1;   /* button: input (external pull-up R7) */

    uart_init();
    announce_ready();

    bool     motorOn     = false;
    bool     lastBtn     = true;
    bool     fullSpeedSaid = false;
    uint8_t  duty        = 0;
    uint8_t  rampCnt     = 0;
    uint32_t sprayedMs   = 0;   /* ~1 ms per loop, good enough for a log */
    bool     byMaster    = false;   /* current spray was started by a '1' */
    uint16_t quietMs     = 0;       /* ~ms since the last '1' */

    while (1) {
        /* SW1: toggle on each press (falling edge) */
        bool btn = BTN_PORT;
        if (lastBtn && !btn) {
            motorOn = !motorOn;
            byMaster = false;
            if (motorOn) {
                sprayedMs = 0;
                fullSpeedSaid = false;
                announce_on("SW1 button");
            } else {
                announce_off("SW1 button", sprayedMs);
            }
        }
        lastBtn = btn;

        /* Commands typed in PuTTY (or sent by the Master later) */
        char cmd = uart_read();
        if (cmd == '1') {
            quietMs = 0;            /* repeated '1' = "keep spraying" */
            if (!motorOn) {
                motorOn = true;
                byMaster = true;
                sprayedMs = 0;
                fullSpeedSaid = false;
                announce_on("remote command");
            }
        } else if (cmd == '0' && motorOn) {
            motorOn = false;
            byMaster = false;
            announce_off("remote command", sprayedMs);
        } else if (cmd == '?') {
            announce_status(motorOn, duty);
        }

#if UART_RX_FROM_MASTER
        /* Fail-safe: the Master's '1' repeats stopped -> stop spraying */
        if (quietMs < 0xFFFF) {
            quietMs++;
        }
        if (motorOn && byMaster && quietMs >= MASTER_TIMEOUT_MS) {
            motorOn = false;
            byMaster = false;
            announce_off("lost Master signal", sprayedMs);
        }
#endif

        /* Soft start up, faster ramp down */
        uint8_t target = motorOn ? DUTY_MAX : 0;
        if (++rampCnt >= RAMP_PERIODS) {
            rampCnt = 0;
            if (duty < target) {
                duty++;
            } else if (duty > target) {
                duty = (duty >= 5) ? (uint8_t)(duty - 5) : 0;
            }
        }

        if (motorOn) {
            sprayedMs++;
            if (!fullSpeedSaid && duty >= DUTY_MAX) {
                fullSpeedSaid = true;
                announce_full_speed();
            }
        }

        LED_LAT = motorOn ? 1 : 0;
        pwm_period(duty);
        uart_send_some();
    }
}
