/*
 * spray_link.c - MASTER -> Spray board link on UART1 (TX RC5, RX RC4).
 * See spray_link.h. Plain register code, 64 MHz clock (FOSC/4 = 16 MHz).
 */
#include <xc.h>
#include "spray_link.h"
#include "lidar_rx.h"

static volatile uint8_t  want;           // main loop wants spray on
static volatile uint16_t want_ms;        // when SPRAY_Set(1) was last called
static volatile uint8_t  active;         // spray currently commanded
static volatile uint8_t  off_left;       // '0' repeats still to send
static volatile uint16_t next_send;      // ms counter left until the next send
static volatile uint8_t  report;         // SPRAY_REPORT_x
static volatile uint16_t report_ms;      // when the Spray board last replied
static volatile uint16_t now_ms;

/* Reply line buffer: only the first 24 characters of each line are kept */
static char    line[25];
static uint8_t line_len;

static void send_byte(uint8_t c)
{
    if (!U1FIFObits.TXBF) U1TXB = c;     // never wait inside the interrupt
}

static uint8_t contains(const char *s)
{
    for (uint8_t i = 0; line[i]; i++) {
        uint8_t k = 0;
        while (s[k] && line[i + k] == s[k]) k++;
        if (!s[k]) return 1;
    }
    return 0;
}

static void line_done(void)
{
    line[line_len] = '\0';
    if (contains("Spray OFF") || contains("Status: idle")) {
        report = SPRAY_REPORT_OFF; report_ms = now_ms;
    } else if (contains("Spray ON") || contains("Status: spray") || contains("Motor at")) {
        report = SPRAY_REPORT_ON;  report_ms = now_ms;
    } else if (contains("ready")) {
        report = SPRAY_REPORT_OFF; report_ms = now_ms;
    }
    line_len = 0;
}

void SPRAY_RxInterrupt(void)
{
    if (PIE4bits.U1RXIE && PIR4bits.U1RXIF) {
        while (!U1FIFObits.RXBE) {
            char c = (char)U1RXB;
            if (c == '\n' || c == '\r') { if (line_len) line_done(); }
            else if (line_len < 24) line[line_len++] = c;
        }
    }
    if (U1ERRIRbits.FERIF)  U1ERRIRbits.FERIF = 0;
    if (U1ERRIRbits.RXFOIF) { U1ERRIRbits.RXFOIF = 0; line_len = 0; }
}

void SPRAY_Tick(uint16_t ms)             // every 1 ms, from the timer interrupt
{
    now_ms = ms;
    uint8_t on = (uint8_t)(want && (uint16_t)(ms - want_ms) < 300u);

    if (on != active) {                  // changed: send right away
        active = on;
        off_left = on ? 0 : 3;
        next_send = 0;
    }
    if (next_send) { next_send--; }
    else if (active) {                   // keep-alive while spraying
        send_byte('1');
        next_send = 200;
    } else if (off_left) {               // stop, repeated 3 times
        send_byte('0');
        off_left--;
        next_send = 100;
    }

    // A reply only counts as current for 2 s; ask for the status once a second
    if (report != SPRAY_REPORT_NONE && (uint16_t)(ms - report_ms) > 2000u) {
        report = SPRAY_REPORT_NONE;
    }
    if ((ms % 1000u) == 500u) send_byte('?');
}

void SPRAY_Initialize(void)
{
    ANSELCbits.ANSELC4 = 0;  TRISCbits.TRISC4 = 1;  INLVLCbits.INLVLC4 = 0;  // RX, TTL levels
    WPUCbits.WPUC4 = 1;                                  // idle high if nothing is plugged in
    // TX is open-drain: it only pulls low, the spray board's pull-up on its RC3 makes the
    // high. Works whether the spray board runs at 3.3 V or 5 V (it is 5 V, like Owen's).
    ANSELCbits.ANSELC5 = 0;  ODCONCbits.ODCC5 = 1;  LATCbits.LATC5 = 1;  TRISCbits.TRISC5 = 0;
    RC5PPS  = 0x20;                                      // RC5 <- UART1 TX
    // Owen's PCB routes the header pin wired to Spray J2 pin 7 to RF3 (not RC5 as on the
    // schematic), so TX goes out on RF3 as well. Push-pull: RF3 may also drive an LED.
    ANSELFbits.ANSELF3 = 0;  LATFbits.LATF3 = 1;  TRISFbits.TRISF3 = 0;
    RF3PPS  = 0x20;                                      // RF3 <- UART1 TX
    U1RXPPS = 0x14;                                      // UART1 RX <- RC4

    // UART1: 9600 baud 8N1. 64 MHz / (4 x (1666 + 1)) = 9598 baud
    U1CON1 = 0x00;
    U1BRGL = (uint8_t)(1666 & 0xFF);
    U1BRGH = (uint8_t)(1666 >> 8);
    U1CON0 = 0xB0;                                       // BRGS = 1, TX on, RX on, async 8-bit
    U1CON2 = 0x80;                                       // keep receiving after an overflow
    U1CON1 = 0x80;                                       // UART on
    PIR4bits.U1RXIF = 0;
    PIE4bits.U1RXIE = 1;

    off_left = 3;                                        // make sure the sprayer starts off
}

void SPRAY_Set(uint8_t on)
{
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;
    want = on ? 1 : 0;
    want_ms = LIDAR_Millis();
    INTCON0bits.GIE = gie;
}

uint8_t SPRAY_Commanded(void)
{
    return active;
}

uint8_t SPRAY_Report(void)
{
    return report;
}
