/*
 * lidar_rx.c - LiDAR board link for the OpenField MASTER board (Owen C.)
 * See lidar_rx.h for wiring, message format and usage. Plain register code,
 * no MCC needed. Assumes the 64 MHz clock set by MCC (FOSC/4 = 16 MHz).
 */
#include <xc.h>
#include "lidar_rx.h"
#include "motor_link.h"
#include "spray_link.h"
#include "cliff_link.h"

static volatile uint16_t ms_count;       // 1 ms tick from Timer0
static volatile uint16_t last_rx_ms;     // time of the last valid line
static volatile uint8_t  have_rx;        // at least one valid line received
static volatile uint8_t  last_flag;      // 1 = obstacle, 0 = clear
static volatile uint16_t last_mm = LIDAR_NO_POINT;
static volatile uint16_t last_range;     // LiDAR board's detection range (0 = not reported)
static volatile uint16_t msg_count;      // valid lines received
static volatile uint16_t raw_count;      // every byte received, valid or not (diagnostics)
static volatile uint8_t  rx_pin = 1;     // 1 = RD1, 2 = RD2 (searched until messages arrive)
static volatile uint16_t pin_switch_ms;  // when the receive pin was last changed
static volatile uint8_t  tx_on;          // 1 = transmitting on the other pin

/* ---------------- line parser ----------------
 * "F\n", "F,DDDD\n" or "F,DDDD,RRRR\n" (a '\r' is ignored). F is 0 or 1,
 * DDDD and RRRR are exactly 4 digits. Anything else drops the line. */
static uint8_t  p_field, p_bad;
static uint8_t  p_dig[3];
static uint16_t p_val[3];

static void parse_reset(void)
{
    p_field = 0; p_bad = 0;
    p_dig[0] = p_dig[1] = p_dig[2] = 0;
    p_val[0] = p_val[1] = p_val[2] = 0;
}

static void tx_enable(uint8_t enable)    // TX goes on the pin we are NOT receiving on
{
    if (enable) {
        // Open-drain TX: it only pulls the line low; the LiDAR board's 10k pull-up (R4,
        // to its 3.3 V) makes the high. Safe even if this Nano runs at 5 V.
        if (rx_pin == 1) { ODCONDbits.ODCD2 = 1; RD2PPS = 0x23; LATDbits.LATD2 = 1; TRISDbits.TRISD2 = 0; }
        else             { ODCONDbits.ODCD1 = 1; RD1PPS = 0x23; LATDbits.LATD1 = 1; TRISDbits.TRISD1 = 0; }
    } else {
        TRISDbits.TRISD1 = 1; TRISDbits.TRISD2 = 1;      // both inputs: never drive the LiDAR's TX line
        RD1PPS = 0x00; RD2PPS = 0x00;
    }
    tx_on = enable;
}

static void parse_byte(uint8_t c)
{
    static const uint8_t width[3] = { 1, 4, 4 };
    if (c == '\r') return;
    if (c == '\n') {
        uint8_t ok = (uint8_t)(!p_bad && p_dig[p_field] == width[p_field] && p_val[0] <= 1u);
        if (ok) {
            last_flag  = (uint8_t)p_val[0];
            last_mm    = (p_field >= 1) ? p_val[1] : LIDAR_NO_POINT;
            if (p_field >= 2) last_range = p_val[2];
            last_rx_ms = ms_count; have_rx = 1; msg_count++;
            if (!tx_on) tx_enable(1);                    // found the LiDAR board: open the reply line
        }
        parse_reset();
        return;
    }
    if (c >= '0' && c <= '9') {
        if (p_dig[p_field] < width[p_field]) {
            p_val[p_field] = (uint16_t)(p_val[p_field] * 10u + (uint16_t)(c - '0'));
            p_dig[p_field]++;
        } else p_bad = 1;
        return;
    }
    if (c == ',' && p_field < 2 && p_dig[p_field] == width[p_field]) { p_field++; return; }
    p_bad = 1;                                           // unexpected character
}

void LIDAR_InterruptHandler(void)
{
    if (PIE3bits.TMR0IE && PIR3bits.TMR0IF) {               // 1 ms tick
        PIR3bits.TMR0IF = 0;
        ms_count++;
        MOTOR_Tick(ms_count);                               // drive signal to the motor board
        SPRAY_Tick(ms_count);                               // commands to the spray board
        CLIFF_Tick(ms_count);                               // cliff signal debounce
        // No valid message for 1.5 s: stop transmitting and try the other pin
        // (RD1 <-> RD2), so it works whichever pin the LiDAR board's TX is on.
        if ((!have_rx || (uint16_t)(ms_count - last_rx_ms) >= 1500u) &&
            (uint16_t)(ms_count - pin_switch_ms) >= 1500u) {
            pin_switch_ms = ms_count;
            if (tx_on) tx_enable(0);
            rx_pin = (rx_pin == 1) ? 2 : 1;
            U2RXPPS = (rx_pin == 1) ? 0x19 : 0x1A;
            parse_reset();
        }
    }
    if (PIE8bits.U2RXIE && PIR8bits.U2RXIF) {               // byte(s) from the LiDAR board
        while (!U2FIFObits.RXBE) { raw_count++; parse_byte(U2RXB); }
    }
    SPRAY_RxInterrupt();                                    // replies from the spray board (UART1)
    if (U2ERRIRbits.FERIF) U2ERRIRbits.FERIF = 0;           // framing error (wrong baud or noise)
    if (U2ERRIRbits.RXFOIF) { U2ERRIRbits.RXFOIF = 0; p_bad = 1; }   // overflow: drop the line
}

/* Only interrupt routine in this project (MVECEN = OFF). See lidar_rx.h. */
void __interrupt() LIDAR_ISR(void)
{
    LIDAR_InterruptHandler();
}

void LIDAR_Initialize(void)
{
    // RD1 and RD2 start as inputs; UART2 RX starts on RD1 and switches pins until messages arrive
    ANSELDbits.ANSELD1 = 0;  TRISDbits.TRISD1 = 1;
    ANSELDbits.ANSELD2 = 0;  TRISDbits.TRISD2 = 1;
    INLVLDbits.INLVLD1 = 0;  INLVLDbits.INLVLD2 = 0;        // TTL input levels: the LiDAR board's
                                                             // 3.3 V signal reads high even at 5 V
    rx_pin = 1;
    U2RXPPS = 0x19;                                          // UART2 RX <- RD1
    parse_reset();

    // UART2: 9600 baud 8N1. 64 MHz / (4 x (1666 + 1)) = 9598 baud
    U2CON1 = 0x00;
    U2BRGL = (uint8_t)(1666 & 0xFF);
    U2BRGH = (uint8_t)(1666 >> 8);
    U2CON0 = 0xB0;                                           // BRGS = 1, TX on, RX on, async 8-bit
    U2CON2 = 0x80;                                           // keep receiving after an overflow
    U2CON1 = 0x80;                                           // UART on
    PIR8bits.U2RXIF = 0;
    PIE8bits.U2RXIE = 1;

    // Timer0: 1 ms interrupt. 16 MHz / 64 = 250 kHz, 250 counts
    T0CON1 = 0x46;
    TMR0H  = 249;
    TMR0L  = 0;
    T0CON0 = 0x80;
    PIR3bits.TMR0IF = 0;
    PIE3bits.TMR0IE = 1;

    INTCON0bits.IPEN = 0;
    INTCON0bits.GIE  = 1;
}

uint16_t LIDAR_Millis(void)
{
    uint16_t a, b;
    do { a = ms_count; b = ms_count; } while (a != b);       // 16-bit read, safe from the interrupt
    return a;
}

uint8_t LIDAR_State(void)
{
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;
    uint16_t now = ms_count, last = last_rx_ms;
    uint8_t ok = have_rx, f = last_flag;
    INTCON0bits.GIE = gie;

    if (!ok || (uint16_t)(now - last) >= LIDAR_TIMEOUT_MS) return LIDAR_LOST;
    return f ? LIDAR_OBSTACLE : LIDAR_CLEAR;
}

uint8_t LIDAR_Obstacle(void)
{
    return (uint8_t)(LIDAR_State() != LIDAR_CLEAR);         // lost board = stop (fail-safe)
}

static uint16_t read16(volatile uint16_t *v)
{
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;
    uint16_t x = *v;
    INTCON0bits.GIE = gie;
    return x;
}

uint16_t LIDAR_DistanceMM(void)
{
    if (LIDAR_State() == LIDAR_LOST) return LIDAR_NO_POINT;
    return read16(&last_mm);
}

uint16_t LIDAR_RangeMM(void)
{
    if (LIDAR_State() == LIDAR_LOST) return 0;
    return read16(&last_range);
}

uint8_t LIDAR_Send(uint8_t c)                               // 1 = sent
{
    if (!tx_on || LIDAR_State() == LIDAR_LOST) return 0;
    for (uint16_t w = 0; w < 5000u && U2FIFObits.TXBF; w++) { }   // ~1 byte time at most
    if (U2FIFObits.TXBF) return 0;
    U2TXB = c;
    return 1;
}

/* "LIDAR:CLEAR   1250mm", "LIDAR:OBSTACLE 466mm", "LIDAR:CLEAR     ----", "LIDAR: NOT FOUND    " */
const char *LIDAR_StatusText(void)
{
    static char line[21];
    uint8_t s = LIDAR_State();
    const char *head = (s == LIDAR_OBSTACLE) ? "LIDAR:OBSTACLE" : "LIDAR:CLEAR   ";
    if (s == LIDAR_LOST) return "LIDAR: NOT FOUND    ";
    for (uint8_t i = 0; i < 14; i++) line[i] = head[i];
    uint16_t mm = LIDAR_DistanceMM();
    if (mm >= LIDAR_NO_POINT) {                              // nothing in front
        line[14] = ' '; line[15] = ' '; line[16] = '-'; line[17] = '-'; line[18] = '-'; line[19] = '-';
    } else {                                                 // 4 characters, right-aligned, then "mm"
        line[14] = (mm >= 1000u) ? (char)('0' + mm / 1000u) : ' ';
        line[15] = (mm >= 100u)  ? (char)('0' + (mm / 100u) % 10u) : ' ';
        line[16] = (mm >= 10u)   ? (char)('0' + (mm / 10u) % 10u) : ' ';
        line[17] = (char)('0' + mm % 10u);
        line[18] = 'm'; line[19] = 'm';
    }
    line[20] = '\0';
    return line;
}

uint16_t LIDAR_MessageCount(void)
{
    uint16_t a, b;
    do { a = msg_count; b = msg_count; } while (a != b);
    return a;
}

uint16_t LIDAR_AgeMs(void)
{
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;
    uint16_t age = have_rx ? (uint16_t)(ms_count - last_rx_ms) : 0xFFFFu;
    INTCON0bits.GIE = gie;
    return age;
}

uint8_t LIDAR_RxPin(void)       { return rx_pin; }
uint16_t LIDAR_RawCount(void)
{
    uint16_t a, b;
    do { a = raw_count; b = raw_count; } while (a != b);
    return a;
}
uint8_t LIDAR_PinLevel(uint8_t pin)                        // 1 = high (a UART line idles high)
{
    return (uint8_t)(pin == 1 ? PORTDbits.RD1 : PORTDbits.RD2);
}
