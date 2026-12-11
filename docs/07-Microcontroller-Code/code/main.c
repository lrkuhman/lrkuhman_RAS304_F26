/*
 * LiDAR subsystem firmware - OpenField (Team 101), Landon Kuhman
 * Board  : LiDAR_Subsystem_LK PCB (schematic rev 1.3)
 * Target : PIC18F57Q43 Curiosity Nano (DM164150), XC8 v3.10, no MCC needed
 * Version: 4 (settings adjustable from the PC visualizer, saved in EEPROM;
 *            dimmable LEDs, green LED flickers with LiDAR data)
 *
 * WHAT IT DOES
 *   1. Reads the Waveshare D500 LiDAR on UART1 (RC7, 230400 baud) and checks
 *      the CRC-8 of every 47-byte packet.
 *   2. Once per scan (about 10 times a second) it decides if there is an
 *      obstacle in front of the robot: at least "min hits" points closer than
 *      the detection range, inside a +/- cone around "front".
 *   3. Sends the result to the MASTER board on UART2 (RB0 = TX -> ribbon pin 2,
 *      RB1 = RX <- ribbon pin 1). Default message: "F,DDDD,RRRR\n"
 *      F = 1 obstacle / 0 clear, DDDD = closest point in the detection cone
 *      in mm (0000-9998, 9999 = nothing in the cone or LiDAR lost),
 *      RRRR = detection range in mm, e.g. "1,0466,0500\n".
 *      9600 baud, every 100 ms and right away on a change.
 *      Commands from the MASTER (single characters):
 *        'T' = LED test (red 0.5 s, green 0.5 s, both 1 s)
 *        '+' / '-' = next longer / shorter range preset
 *      If the LiDAR stops sending data the board reports "obstacle"
 *      (or goes silent, if set that way) so the robot does not drive blind.
 *   4. Talks to the PC over the Nano's USB COM port (UART5, 230400 baud):
 *        board -> PC : raw LiDAR stream + status frames (10/s) + config frames
 *        PC -> board : commands to read, change and save the settings
 *      Use LiDAR_Visualizer.html (Chrome/Edge) or lidar_view.py.
 *
 * Settings live in a config block. They start from CFG_DEFAULT below, are
 * changed live by the visualizer, and are kept over power-off once you press
 * "Save to board" (data EEPROM at 0x380000).
 *
 * PINS (match the PCB)
 *   RC7 LiDAR TX in (JP3)      RC6 LiDAR PWM (left as an input = D500 internal 10 Hz)
 *   RB1 UART2 RX (JP4)         RB0 UART2 TX (JP5)
 *   RD0 red DEBUG LED (D3)     RD1 green LIDAR OK LED (D4)
 *   RA4 button SW1, active-low (R7 pull-up, R8/C9 debounce)
 *   RF0/RF1 USB virtual COM port (Curiosity Nano debugger)
 *
 * LEDS
 *   Green (LIDAR)   : flickers like a hard-drive light as valid LiDAR packets
 *                     arrive (or steady on while data is good - led_mode 1).
 *                     Off = no valid LiDAR data.
 *   Both LEDs are dimmed by software PWM (led_level, 0-32; Timer2, 500 Hz).
 *   Red   (DEBUG)   : on while the board reports "obstacle" to the MASTER.
 *                     Blinks N times after a range change (N = preset number).
 *                     Fast blink = STOP latched.
 */

#pragma config FEXTOSC = OFF            // no external crystal
#pragma config RSTOSC  = HFINTOSC_64MHZ // 64 MHz internal oscillator
#pragma config WDTE    = OFF            // watchdog off
#pragma config LVP     = ON             // low-voltage programming (Curiosity Nano)
#pragma config MVECEN  = OFF            // one interrupt routine, no vector table

#include <xc.h>
#include <stdint.h>
#include <string.h>

#define _XTAL_FREQ 64000000UL

/* ---- button modes ---- */
#define BTN_MODE_RANGE      1   // press: next range preset
#define BTN_MODE_TEST_HOLD  2   // hold : forces "obstacle" while held
#define BTN_MODE_STOP_LATCH 3   // press: toggles a latched STOP
#define BTN_MODE_SET_FRONT  4   // press: next range; hold 2 s: front = closest object
#define BTN_MODE_COMBO      5   // press: next range; hold 1 s: forces "obstacle" while held

/* ======================================================================
 *  SETTINGS (the visualizer can change all of these at run time)
 *  Byte layout is shared with LiDAR_Visualizer.html - do not reorder.
 * ====================================================================== */
typedef struct {
    uint16_t range_mm;          //  0  detection range
    uint16_t preset[4];         //  2  ranges the button cycles through
    uint16_t hysteresis_mm;     // 10  stays "obstacle" until this much further than the range
    uint16_t min_valid_mm;      // 12  ignore closer returns (robot's own frame)
    uint16_t front_offset;      // 14  LiDAR angle of the robot's front, 0.01 deg
    uint16_t report_ms;         // 16  how often the value is sent to the MASTER
    uint16_t lidar_timeout_ms;  // 18  no good packet this long = LiDAR lost
    uint8_t  cone_half_deg;     // 20  look +/- this many degrees around front
    uint8_t  min_hits;          // 21  points needed in one scan
    uint8_t  clear_scans;       // 22  clear scans in a row before reporting "clear"
    uint8_t  min_intensity;     // 23  ignore weaker returns (0-255)
    uint8_t  button_mode;       // 24  BTN_MODE_*
    uint8_t  team_baud;         // 25  0=9600 1=19200 2=38400 3=57600 4=115200
    uint8_t  team_format;       // 26  0 = "F,DDDD,RRRR\n" (flag, closest mm, range mm), 1 = raw byte, 2 = "F\n"
    uint8_t  invert;            // 27  0: 1 = obstacle, 1: 1 = clear
    uint8_t  lost_mode;         // 28  LiDAR lost: 0 = report obstacle, 1 = stop sending
    uint8_t  led_level;         // 29  LED brightness, 0 (off) - 32 (full)
    uint8_t  led_mode;          // 30  green LED: 0 = flicker with data, 1 = steady when OK
} config_t;                     // 31 bytes

#define CFG_V1_LEN 29           // firmware v2 settings (before the LED bytes)
typedef char config_size_check[(sizeof(config_t) == 31) ? 1 : -1];

static const config_t CFG_DEFAULT = {
    500,                        // range_mm
    { 300, 500, 800, 1200 },    // presets
    100,                        // hysteresis_mm
    60,                         // min_valid_mm
    0,                          // front_offset
    100,                        // report_ms
    300,                        // lidar_timeout_ms
    30,                         // cone_half_deg
    3,                          // min_hits
    3,                          // clear_scans
    10,                         // min_intensity
    BTN_MODE_COMBO,             // button_mode
    0,                          // team_baud = 9600
    0,                          // team_format = flag + distance
    0,                          // invert
    0,                          // lost_mode = report obstacle
    6,                          // led_level (6/32, about 19 %)
    0                           // led_mode = flicker with data
};

static const uint16_t TEAM_BRG[5] = { 1666, 832, 416, 277, 138 };  // 64 MHz, BRGS=1

#define FW_VERSION  4
static volatile uint8_t LED_DBG;        // red   (RD0), 1 = on - written to the pin by the PWM in the ISR
static volatile uint8_t LED_STAT;       // green (RD1), 1 = on
static volatile uint8_t led_pwm_level;  // copy of cfg.led_level for the ISR
#define BTN_IN      PORTAbits.RA4       // 0 = pressed

#define PKT_LEN     47                  // D500 packet:  54 2C ... CRC
#define STATUS_LEN  30                  // status frame: A5 5A ... CRC
#define CONFIG_LEN  36                  // config frame: A5 5B ver saved cfg[31] CRC
#define NO_POINT    0xFFFFu

#define CMD_GET     0x01                // PC -> board:  C3 3C cmd len payload CRC
#define CMD_SET     0x02
#define CMD_SAVE    0x03
#define CMD_DEFAULT 0x04
#define CMD_ACTION  0x05
#define ACT_AIM_NEAREST 1
#define ACT_STOP_TOGGLE 2
#define ACT_FORCE_ON    3
#define ACT_FORCE_OFF   4
#define ACT_NEXT_RANGE  5
#define ACT_REVERT      6

static config_t cfg, cfg_saved;

/* ---------------- interrupt-driven buffers ---------------- */
static volatile uint16_t tick_ms;                       // 1 ms timer
static volatile uint8_t  lrx_buf[256];                  // LiDAR bytes in (UART1)
static volatile uint8_t  lrx_head, lrx_tail, lrx_overflow;
static volatile uint8_t  usb_buf[256];                  // bytes out to the PC (UART5)
static volatile uint8_t  usb_head, usb_tail;
static volatile uint8_t  pcrx_buf[64];                  // command bytes from the PC (UART5)
static volatile uint8_t  pcrx_head, pcrx_tail;
static uint8_t team_buf[32];                            // bytes out to the MASTER (UART2)
static uint8_t team_head, team_tail;

void __interrupt() isr(void)
{
    static uint8_t pwm_cnt;
    if (PIR3bits.TMR2IF) {                              // 16 kHz: LED dimming, 32 steps = 500 Hz
        PIR3bits.TMR2IF = 0;
        pwm_cnt = (uint8_t)((pwm_cnt + 1) & 31);
        uint8_t lit = (uint8_t)(pwm_cnt < led_pwm_level);
        LATDbits.LATD0 = (uint8_t)(LED_DBG && lit);
        LATDbits.LATD1 = (uint8_t)(LED_STAT && lit);
    }
    if (PIR3bits.TMR0IF) {                              // 1 ms tick
        PIR3bits.TMR0IF = 0;
        tick_ms++;
    }
    if (PIR4bits.U1RXIF) {                              // LiDAR byte(s)
        while (!U1FIFObits.RXBE) {
            uint8_t b = U1RXB;
            uint8_t n = (uint8_t)(lrx_head + 1);
            if (n != lrx_tail) { lrx_buf[lrx_head] = b; lrx_head = n; }
            else lrx_overflow = 1;
        }
    }
    if (PIR13bits.U5RXIF) {                             // command byte(s) from the PC
        while (!U5FIFObits.RXBE) {
            uint8_t b = U5RXB;
            uint8_t n = (uint8_t)((pcrx_head + 1) & 63);
            if (n != pcrx_tail) { pcrx_buf[pcrx_head] = b; pcrx_head = n; }
        }
    }
    if (PIE13bits.U5TXIE && PIR13bits.U5TXIF) {         // room in the USB UART
        while (!U5FIFObits.TXBF) {
            if (usb_tail == usb_head) { PIE13bits.U5TXIE = 0; break; }
            U5TXB = usb_buf[usb_tail];
            usb_tail++;
        }
    }
}

static uint16_t now_ms(void)                            // safe 16-bit read of tick_ms
{
    uint16_t a, b;
    do { a = tick_ms; b = tick_ms; } while (a != b);
    return a;
}

/* ---------------- hardware setup ---------------- */
static void io_init(void)
{
    ANSELD = 0x00;
    TRISDbits.TRISD0 = 0; TRISDbits.TRISD1 = 0;
    LATDbits.LATD0 = 0; LATDbits.LATD1 = 0;
    ANSELAbits.ANSELA4 = 0; TRISAbits.TRISA4 = 1;       // button
    ANSELCbits.ANSELC6 = 0; TRISCbits.TRISC6 = 1;       // LiDAR PWM: high-Z = internal speed control
}

static void timer0_init(void)                           // 1 kHz interrupt
{
    T0CON1 = 0x46;                                      // FOSC/4 (16 MHz), sync, 1:64 -> 250 kHz
    TMR0H  = 249;                                       // 250 counts = 1 ms
    TMR0L  = 0;
    T0CON0 = 0x80;                                      // on, 8-bit, postscaler 1:1
    PIR3bits.TMR0IF = 0;
    PIE3bits.TMR0IE = 1;
}

static void lidar_uart_init(void)                       // UART1, RX only, RC7
{
    ANSELCbits.ANSELC7 = 0; TRISCbits.TRISC7 = 1;
    U1RXPPS = 0x17;                                     // UART1 RX <- RC7
    U1BRGL = 68; U1BRGH = 0;                            // 64 MHz / (4 x 69) = 231884 baud
    U1CON0 = 0x90;                                      // BRGS=1, RXEN=1, async 8-bit
    U1CON2 = 0x80;                                      // RUNOVF=1
    U1CON1 = 0x80;                                      // ON
    PIE4bits.U1RXIE = 1;
}

static void usb_uart_init(void)                         // UART5 <-> Nano debugger USB COM port
{
    ANSELFbits.ANSELF0 = 0; ANSELFbits.ANSELF1 = 0;
    TRISFbits.TRISF0 = 0; TRISFbits.TRISF1 = 1;
    RF0PPS  = 0x2C;                                     // RF0 <- UART5 TX
    U5RXPPS = 0x29;                                     // UART5 RX <- RF1
    U5BRGL = 68; U5BRGH = 0;                            // 231884 baud
    U5CON0 = 0xB0;                                      // BRGS=1, TXEN=1, RXEN=1
    U5CON2 = 0x80;
    U5CON1 = 0x80;
    PIE13bits.U5RXIE = 1;
}

static void team_uart_apply(void)                       // UART2 on the ribbon cable
{
    U2CON1 = 0x00;                                      // off while changing the baud rate
    ANSELBbits.ANSELB0 = 0; ANSELBbits.ANSELB1 = 0;
    TRISBbits.TRISB0 = 0;                               // RB0 = TX (ribbon pin 2, through JP5)
    TRISBbits.TRISB1 = 1;                               // RB1 = RX (ribbon pin 1, through JP4, R4 pull-up)
    RB0PPS  = 0x23;                                     // RB0 <- UART2 TX
    U2RXPPS = 0x09;                                     // UART2 RX <- RB1
    uint16_t brg = TEAM_BRG[cfg.team_baud];
    U2BRGL = (uint8_t)(brg & 0xFF);
    U2BRGH = (uint8_t)(brg >> 8);
    U2CON0 = 0xB0;                                      // BRGS=1, TXEN=1, RXEN=1
    U2CON2 = 0x80;
    U2CON1 = 0x80;                                      // ON
}

static void timer2_init(void)                           // 16 kHz interrupt for LED PWM
{
    T2CLKCON = 0x01;                                    // FOSC/4 = 16 MHz
    T2HLT    = 0x00;                                    // free running
    T2PR     = 249;                                     // 250 counts
    T2TMR    = 0;
    T2CON    = 0xA0;                                    // on, prescaler 1:4 -> 4 MHz / 250 = 16 kHz
    PIR3bits.TMR2IF = 0;
    PIE3bits.TMR2IE = 1;
}

/* ---------------- CRC-8 (polynomial 0x4D, LDRobot protocol) ---------------- */
static uint8_t crc_table[256];

static void crc_init(void)
{
    for (uint16_t i = 0; i < 256; i++) {
        uint8_t c = (uint8_t)i;
        for (uint8_t k = 0; k < 8; k++)
            c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x4D) : (uint8_t)(c << 1);
        crc_table[i] = c;
    }
}

static uint8_t crc_buf(const uint8_t *p, uint8_t n)
{
    uint8_t c = 0;
    while (n--) c = crc_table[c ^ *p++];
    return c;
}

/* ---------------- data EEPROM (0x380000) ----------------
 * byte 0 = 'L', byte 1 = layout version, then the config, then a CRC.
 * Version 1 (firmware v2): 29-byte config, CRC at 31.
 * Version 2 (firmware v3): 31-byte config, CRC at 33. */
#define EE_MAGIC   0x4C
#define EE_VERSION 2
#define EE_LEN     (2 + sizeof(config_t) + 1)

static uint8_t ee_read(uint8_t a)
{
    NVMADRU = 0x38; NVMADRH = 0x00; NVMADRL = a;
    NVMCON1bits.CMD = 0;                                // read byte
    NVMCON0bits.GO = 1;                                 // a read finishes in one cycle
    NOP(); NOP();
    return NVMDATL;
}

static void ee_write(uint8_t a, uint8_t v)
{
    if (ee_read(a) == v) return;                        // save wear: skip unchanged bytes
    NVMADRU = 0x38; NVMADRH = 0x00; NVMADRL = a;
    NVMDATL = v;
    NVMCON1bits.CMD = 3;                                // write byte
    uint8_t gie = INTCON0bits.GIE;
    INTCON0bits.GIE = 0;                                // unlock sequence must not be interrupted
    NVMLOCK = 0x55;
    NVMLOCK = 0xAA;
    NVMCON0bits.GO = 1;
    INTCON0bits.GIE = gie;
    for (uint16_t w = 0; w < 60000u && NVMCON0bits.GO; w++) { }   // ~4 ms write, never hang
    NVMCON1bits.CMD = 0;
}

static uint8_t ee_load(config_t *c)                     // 1 = valid settings found
{
    uint8_t img[EE_LEN];
    for (uint8_t i = 0; i < EE_LEN; i++) img[i] = ee_read(i);
    if (img[0] != EE_MAGIC) return 0;
    if (img[1] == EE_VERSION && crc_buf(img, EE_LEN - 1) == img[EE_LEN - 1]) {
        memcpy(c, &img[2], sizeof(config_t));
        return 1;
    }
    if (img[1] == 1 && crc_buf(img, 2 + CFG_V1_LEN) == img[2 + CFG_V1_LEN]) {   // older save: keep it
        *c = CFG_DEFAULT;
        memcpy(c, &img[2], CFG_V1_LEN);
        return 1;
    }
    return 0;
}

static void ee_save(const config_t *c)
{
    uint8_t img[EE_LEN];
    img[0] = EE_MAGIC; img[1] = EE_VERSION;
    memcpy(&img[2], c, sizeof(config_t));
    img[EE_LEN - 1] = crc_buf(img, EE_LEN - 1);
    for (uint8_t i = 0; i < EE_LEN; i++) ee_write(i, img[i]);
}

/* ---------------- settings ---------------- */
static uint16_t clamp16(uint16_t v, uint16_t lo, uint16_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
static uint8_t  clamp8 (uint8_t v,  uint8_t lo,  uint8_t hi)  { return v < lo ? lo : (v > hi ? hi : v); }

static void cfg_sanitize(config_t *c)
{
    c->range_mm = clamp16(c->range_mm, 50, 8000);
    for (uint8_t i = 0; i < 4; i++) c->preset[i] = clamp16(c->preset[i], 50, 8000);
    c->hysteresis_mm    = clamp16(c->hysteresis_mm, 0, 2000);
    c->min_valid_mm     = clamp16(c->min_valid_mm, 0, 1000);
    if (c->front_offset >= 36000u) c->front_offset = (uint16_t)(c->front_offset % 36000u);
    c->report_ms        = clamp16(c->report_ms, 20, 2000);
    c->lidar_timeout_ms = clamp16(c->lidar_timeout_ms, 100, 5000);
    c->cone_half_deg    = clamp8(c->cone_half_deg, 1, 180);
    c->min_hits         = clamp8(c->min_hits, 1, 50);
    c->clear_scans      = clamp8(c->clear_scans, 1, 20);
    if (c->button_mode < BTN_MODE_RANGE || c->button_mode > BTN_MODE_COMBO) c->button_mode = BTN_MODE_COMBO;
    if (c->team_baud > 4)   c->team_baud = 0;
    if (c->team_format > 2) c->team_format = 0;
    if (c->invert > 1)      c->invert = 1;
    if (c->lost_mode > 1)   c->lost_mode = 1;
    if (c->led_level > 32)  c->led_level = 32;
    if (c->led_mode > 1)    c->led_mode = 0;
}

static uint8_t cfg_dirty(void) { return (uint8_t)(memcmp(&cfg, &cfg_saved, sizeof(config_t)) != 0); }

/* ---------------- output helpers ---------------- */
static uint8_t usb_dropped;

static void usb_put(uint8_t b)
{
    uint8_t n = (uint8_t)(usb_head + 1);
    if (n == usb_tail) { if (usb_dropped < 255) usb_dropped++; return; }
    usb_buf[usb_head] = b;
    usb_head = n;
    PIE13bits.U5TXIE = 1;
}

static void team_put(uint8_t b)
{
    uint8_t n = (uint8_t)((team_head + 1) & 31);
    if (n == team_tail) return;
    team_buf[team_head] = b;
    team_head = n;
}

static void team_pump(void)
{
    while (team_tail != team_head && !U2FIFObits.TXBF) {
        U2TXB = team_buf[team_tail];
        team_tail = (uint8_t)((team_tail + 1) & 31);
    }
}

/* ---------------- state ---------------- */
static uint8_t  pkt[PKT_LEN];
static uint8_t  p_idx, p_crc;
static uint8_t  have_pkt;
static uint8_t  act_req, act_seed;                      // a good packet arrived (for the green flicker)
static uint16_t last_pkt_ms;
static uint16_t good_pkts, bad_pkts, speed_dps;

static uint8_t  lidar_ok;
static uint8_t  obstacle_lidar;
static uint8_t  clear_count;
static uint8_t  test_held, ui_force, stop_latched;
static uint8_t  btn_stable;

static uint16_t last_ang;
static uint8_t  s_hits, s_hold;
static uint16_t s_min = NO_POINT;
static uint16_t s_near = NO_POINT, s_near_ang;
static uint16_t front_min = NO_POINT;
static uint16_t near_mm = NO_POINT, near_ang;
static uint8_t  hits_last;

static uint16_t team_dist_sent = 9999, team_tx_count;
static uint8_t  last_tx_value = 0xFF;
static uint16_t uptime_s;

static uint16_t rd16(uint8_t i) { return (uint16_t)pkt[i] | ((uint16_t)pkt[i + 1] << 8); }

static uint8_t obstacle_out(void)                       // obstacle as seen by the MASTER
{
    if (!lidar_ok)    return 1;
    if (stop_latched) return 1;
    if (test_held || ui_force) return 1;
    return obstacle_lidar;
}

static uint8_t silent(void) { return (uint8_t)(!lidar_ok && cfg.lost_mode == 1); }

/* ---------------- obstacle decision ---------------- */
static void end_of_scan(void)
{
    if (s_hits >= cfg.min_hits) {
        obstacle_lidar = 1;
        clear_count = 0;
    } else if (obstacle_lidar && s_hold >= cfg.min_hits) {
        clear_count = 0;
    } else if (obstacle_lidar) {
        if (++clear_count >= cfg.clear_scans) { obstacle_lidar = 0; clear_count = 0; }
    }
    front_min = s_min; hits_last = s_hits;
    near_mm = s_near; near_ang = s_near_ang;
    s_hits = 0; s_hold = 0; s_min = NO_POINT; s_near = NO_POINT;
}

static void process_packet(void)
{
    uint16_t start = rd16(4), end = rd16(42);
    if (start >= 36000u || end >= 36000u) return;
    uint16_t span = (end >= start) ? (uint16_t)(end - start) : (uint16_t)(end + 36000u - start);
    if (span > 3000u) return;
    speed_dps = rd16(2);
    uint16_t thr  = cfg.range_mm;
    uint16_t hold = thr + cfg.hysteresis_mm;
    uint16_t cone = (uint16_t)cfg.cone_half_deg * 100u;
    uint16_t fo   = cfg.front_offset;

    for (uint8_t i = 0; i < 12; i++) {
        uint16_t mm  = rd16((uint8_t)(6 + 3 * i));
        uint8_t  inten = pkt[8 + 3 * i];
        uint16_t ang = start + (uint16_t)(((uint32_t)span * i) / 11u);
        if (ang >= 36000u) ang -= 36000u;

        if (ang < last_ang && (uint16_t)(last_ang - ang) > 18000u) end_of_scan();
        last_ang = ang;

        if (mm == 0 || mm < cfg.min_valid_mm || inten < cfg.min_intensity) continue;
        if (mm < s_near) { s_near = mm; s_near_ang = ang; }

        uint16_t rel = (ang >= fo) ? (uint16_t)(ang - fo) : (uint16_t)(ang + (36000u - fo));
        if (rel <= cone || rel >= (uint16_t)(36000u - cone)) {
            if (mm < s_min) s_min = mm;
            if (mm < thr  && s_hits < 255) s_hits++;
            if (mm < hold && s_hold < 255) s_hold++;
        }
    }
}

static uint8_t parse_byte(uint8_t b)                    // 1 at the end of every 47-byte frame
{
    if (p_idx == 0) {
        if (b == 0x54) { pkt[0] = b; p_crc = crc_table[b]; p_idx = 1; }
        return 0;
    }
    if (p_idx == 1) {
        if (b == 0x2C)      { pkt[1] = b; p_crc = crc_table[p_crc ^ b]; p_idx = 2; }
        else if (b == 0x54) { p_crc = crc_table[b]; }
        else                  p_idx = 0;
        return 0;
    }
    if (p_idx < PKT_LEN - 1) {
        pkt[p_idx++] = b;
        p_crc = crc_table[p_crc ^ b];
        return 0;
    }
    p_idx = 0;
    if (b == p_crc) {
        good_pkts++;
        have_pkt = 1;
        last_pkt_ms = now_ms();
        act_req = 1; act_seed = b;                      // CRC byte = cheap random number
        process_packet();
    } else {
        bad_pkts++;
    }
    return 1;
}

/* ---------------- frames to the PC ---------------- */
static void put16(uint8_t *f, uint8_t i, uint16_t v) { f[i] = (uint8_t)v; f[i + 1] = (uint8_t)(v >> 8); }

static void send_status(void)
{
    uint8_t f[STATUS_LEN];
    f[0] = 0xA5; f[1] = 0x5A;
    f[2] = (uint8_t)(obstacle_out() | (obstacle_lidar << 1) | (lidar_ok << 2) |
                     ((test_held | ui_force) << 3) | (stop_latched << 4) |
                     (btn_stable << 5) | (cfg_dirty() << 6) | (silent() << 7));
    put16(f, 3, cfg.range_mm);
    f[5] = cfg.cone_half_deg;
    put16(f, 6, front_min);
    put16(f, 8, cfg.front_offset);
    f[10] = hits_last;
    put16(f, 11, near_mm);
    put16(f, 13, near_ang);
    put16(f, 15, good_pkts);
    put16(f, 17, bad_pkts);
    put16(f, 19, team_dist_sent);                       // distance in the last message (mm)
    put16(f, 21, team_tx_count);
    f[23] = last_tx_value;
    put16(f, 24, uptime_s);
    put16(f, 26, speed_dps);
    f[28] = usb_dropped;
    f[29] = crc_buf(f, STATUS_LEN - 1);
    for (uint8_t i = 0; i < STATUS_LEN; i++) usb_put(f[i]);
}

static void send_config(void)
{
    uint8_t f[CONFIG_LEN];
    f[0] = 0xA5; f[1] = 0x5B; f[2] = FW_VERSION; f[3] = (uint8_t)!cfg_dirty();
    memcpy(&f[4], &cfg, sizeof(config_t));
    f[CONFIG_LEN - 1] = crc_buf(f, CONFIG_LEN - 1);
    for (uint8_t i = 0; i < CONFIG_LEN; i++) usb_put(f[i]);
}

/* ---------------- team bus ---------------- */
static void team_report(uint8_t obstacle)
{
    uint8_t v = (uint8_t)((obstacle ? 1 : 0) ^ cfg.invert);
    uint16_t d = (lidar_ok && front_min != NO_POINT) ? front_min : 9999u;
    if (d > 9999u) d = 9999u;
    if (cfg.team_format == 1) {                         // raw byte
        team_put(v);
        last_tx_value = v;
    } else {
        team_put((uint8_t)('0' + v));
        if (cfg.team_format == 0) {                     // ",DDDD,RRRR"
            uint16_t r = cfg.range_mm > 9999u ? 9999u : cfg.range_mm;
            team_put(',');
            team_put((uint8_t)('0' + d / 1000u));
            team_put((uint8_t)('0' + (d / 100u) % 10u));
            team_put((uint8_t)('0' + (d / 10u) % 10u));
            team_put((uint8_t)('0' + d % 10u));
            team_put(',');
            team_put((uint8_t)('0' + r / 1000u));
            team_put((uint8_t)('0' + (r / 100u) % 10u));
            team_put((uint8_t)('0' + (r / 10u) % 10u));
            team_put((uint8_t)('0' + r % 10u));
        }
        team_put('\n');
        last_tx_value = (uint8_t)('0' + v);
    }
    team_dist_sent = d;
    team_tx_count++;
}

/* ---------------- LEDs ---------------- */
static uint8_t  blink_count, blink_on;
static uint16_t blink_t;
static uint8_t  led_test;                               // 1 = LED test running (command 'T')
static uint16_t led_test_t;
static uint8_t  act_on, act_len, act_gap;
static uint16_t act_t;

/* Green LED like a hard-drive light: each burst of packets lights it for a
 * short, irregular time, then it must rest before it can light again. No
 * data = no light. On/off times come from the packet CRCs, so the pattern
 * follows the real data stream. */
static void activity_task(uint16_t t)
{
    if (act_on) {
        if ((uint16_t)(t - act_t) >= act_len) {
            act_on = 0; act_t = t;
            act_gap = (uint8_t)(15 + (act_seed & 0x1F));        // 15-46 ms dark
        }
    } else if (act_req && (uint16_t)(t - act_t) >= act_gap) {
        act_on = 1; act_t = t;
        act_len = (uint8_t)(12 + ((act_seed >> 3) & 0x1F));     // 12-43 ms lit
    }
    act_req = 0;
}

static void blink(uint8_t n, uint16_t t) { blink_count = n; blink_on = 0; blink_t = t; LED_DBG = 0; }

static void led_task(uint16_t t)
{
    led_pwm_level = cfg.led_level;
    activity_task(t);
    LED_STAT = cfg.led_mode ? lidar_ok : (uint8_t)(lidar_ok && act_on);
    if (led_test) {                                     // same pattern as the MASTER's LED test
        uint16_t e = (uint16_t)(t - led_test_t);
        if (e < 500u)       { LED_DBG = 1; LED_STAT = 0; }     // red
        else if (e < 1000u) { LED_DBG = 0; LED_STAT = 1; }     // green
        else if (e < 2000u) { LED_DBG = 1; LED_STAT = 1; }     // both
        else                { led_test = 0; LED_DBG = 0; LED_STAT = 0; }
        return;
    }
    if (blink_count) {
        if ((uint16_t)(t - blink_t) >= 200u) {
            blink_t = t;
            if (blink_on) { LED_DBG = 0; blink_on = 0; blink_count--; }
            else          { LED_DBG = 1; blink_on = 1; }
        }
    } else if (stop_latched) {
        LED_DBG = (uint8_t)((t >> 7) & 1);
    } else {
        LED_DBG = obstacle_out();
    }
}

/* ---------------- actions (button and PC) ---------------- */
static void next_range(uint16_t t)
{
    uint8_t i = 0;
    while (i < 4 && cfg.preset[i] != cfg.range_mm) i++;
    i = (i >= 4) ? 0 : (uint8_t)((i + 1) & 3);
    cfg.range_mm = cfg.preset[i];
    clear_count = 0;
    blink((uint8_t)(i + 1), t);
}

static void range_blink(uint16_t t)                     // blink the preset number (1-4) if the range is one
{
    for (uint8_t i = 0; i < 4; i++)
        if (cfg.preset[i] == cfg.range_mm) { blink((uint8_t)(i + 1), t); return; }
}

static void range_step(int8_t dir, uint16_t t)          // next longer (+1) / shorter (-1) preset
{
    uint16_t best = 0;
    for (uint8_t i = 0; i < 4; i++) {
        uint16_t p = cfg.preset[i];
        if (dir > 0 && p > cfg.range_mm && (best == 0 || p < best)) best = p;
        if (dir < 0 && p < cfg.range_mm && (best == 0 || p > best)) best = p;
    }
    if (best) { cfg.range_mm = best; clear_count = 0; range_blink(t); }
    else blink(1, t);                                   // already at the end
}

static void aim_nearest(uint16_t t)
{
    if (near_mm != NO_POINT && near_mm < 1500u) { cfg.front_offset = near_ang; blink(5, t); }
    else blink(1, t);
}

/* ---------------- button ---------------- */
static uint8_t  btn_cand, btn_long;
static uint16_t btn_cand_t, btn_press_t;

static void button_task(uint16_t t, uint8_t *changed)
{
    uint8_t mode = cfg.button_mode;
    uint16_t long_ms = (mode == BTN_MODE_SET_FRONT) ? 2000u : 1000u;
    uint8_t raw = (uint8_t)(BTN_IN == 0);
    if (raw != btn_cand) { btn_cand = raw; btn_cand_t = t; return; }
    if (btn_cand != btn_stable && (uint16_t)(t - btn_cand_t) >= 20u) {
        btn_stable = btn_cand;
        if (btn_stable) {                               // pressed
            btn_press_t = t; btn_long = 0;
            if (mode == BTN_MODE_TEST_HOLD) test_held = 1;
        } else {                                        // released
            test_held = 0;
            if (!btn_long) {
                if (mode == BTN_MODE_RANGE || mode == BTN_MODE_COMBO || mode == BTN_MODE_SET_FRONT) {
                    next_range(t); *changed = 1;
                } else if (mode == BTN_MODE_STOP_LATCH) {
                    stop_latched = (uint8_t)!stop_latched;
                }
            }
        }
    }
    if (btn_stable && !btn_long && (uint16_t)(t - btn_press_t) >= long_ms) {
        btn_long = 1;
        if (mode == BTN_MODE_COMBO) test_held = 1;
        else if (mode == BTN_MODE_SET_FRONT) { aim_nearest(t); *changed = 1; }
    }
}

static uint16_t team_rx_count;

static void team_rx_poll(uint16_t t, uint8_t *changed)  // single-character commands from the MASTER
{
    if (U2ERRIRbits.RXFOIF) U2ERRIRbits.RXFOIF = 0;
    while (!U2FIFObits.RXBE) {
        uint8_t c = U2RXB;
        team_rx_count++;
        if (c == 'T')      { led_test = 1; led_test_t = t; }
        else if (c == '+') { range_step(1, t);  *changed = 1; }
        else if (c == '-') { range_step(-1, t); *changed = 1; }
    }
}

/* ---------------- commands from the PC ----------------
 * C3 3C cmd len payload[len] crc   (crc over cmd, len, payload) */
static uint8_t  cmd_buf[2 + 32];
static uint8_t  c_state, c_idx, c_len;
static uint16_t c_time;

static void handle_command(uint16_t t, uint8_t *changed)
{
    uint8_t cmd = cmd_buf[0], len = cmd_buf[1];
    uint8_t *pl = &cmd_buf[2];
    switch (cmd) {
    case CMD_SET:
        if (len == sizeof(config_t)) {
            config_t n;
            memcpy(&n, pl, sizeof(config_t));
            cfg_sanitize(&n);
            uint8_t baud_changed = (uint8_t)(n.team_baud != cfg.team_baud);
            uint8_t range_changed = (uint8_t)(n.range_mm != cfg.range_mm);
            if (range_changed) clear_count = 0;
            cfg = n;
            if (range_changed) range_blink(t);          // blink the preset number
            if (baud_changed) team_uart_apply();
        }
        break;
    case CMD_SAVE:
        ee_save(&cfg);
        cfg_saved = cfg;
        lrx_overflow = 1;                               // the EEPROM write paused LiDAR processing
        break;
    case CMD_DEFAULT:
        cfg = CFG_DEFAULT;
        team_uart_apply();
        break;
    case CMD_ACTION:
        if (len >= 1) {
            switch (pl[0]) {
            case ACT_AIM_NEAREST: aim_nearest(t); break;
            case ACT_STOP_TOGGLE: stop_latched = (uint8_t)!stop_latched; break;
            case ACT_FORCE_ON:    ui_force = 1; break;
            case ACT_FORCE_OFF:   ui_force = 0; break;
            case ACT_NEXT_RANGE:  next_range(t); break;
            case ACT_REVERT:                            // re-read what is stored in EEPROM
                if (ee_load(&cfg_saved)) cfg_sanitize(&cfg_saved);
                cfg = cfg_saved;
                team_uart_apply();
                break;
            default: break;
            }
        }
        break;
    case CMD_GET:
    default:
        break;
    }
    *changed = 1;                                       // always answer with the current config
}

static void command_poll(uint16_t t, uint8_t *changed)
{
    if (U5ERRIRbits.RXFOIF) U5ERRIRbits.RXFOIF = 0;
    if (c_state && (uint16_t)(t - c_time) > 200u) c_state = 0;   // stale partial command
    while (pcrx_tail != pcrx_head) {
        uint8_t b = pcrx_buf[pcrx_tail];
        pcrx_tail = (uint8_t)((pcrx_tail + 1) & 63);
        c_time = t;
        switch (c_state) {
        case 0: if (b == 0xC3) c_state = 1; break;
        case 1: c_state = (b == 0x3C) ? 2 : (b == 0xC3 ? 1 : 0); break;
        case 2: cmd_buf[0] = b; c_state = 3; break;
        case 3:
            if (b > 32) { c_state = 0; break; }
            cmd_buf[1] = b; c_len = b; c_idx = 2;
            c_state = c_len ? 4 : 5;
            break;
        case 4:
            cmd_buf[c_idx++] = b;
            if (c_idx == (uint8_t)(2 + c_len)) c_state = 5;
            break;
        case 5:
            c_state = 0;
            if (crc_buf(cmd_buf, (uint8_t)(2 + c_len)) == b) handle_command(t, changed);
            break;
        default: c_state = 0; break;
        }
    }
}

/* ---------------- main ---------------- */
void main(void)
{
    io_init();
    crc_init();
    if (!ee_load(&cfg_saved)) cfg_saved = CFG_DEFAULT;  // first power-up: defaults
    cfg_sanitize(&cfg_saved);
    cfg = cfg_saved;

    usb_uart_init();
    team_uart_apply();
    lidar_uart_init();
    timer0_init();
    timer2_init();
    led_pwm_level = cfg.led_level;
    INTCON0bits.IPEN = 0;
    INTCON0bits.GIE  = 1;

    uint16_t last_t = now_ms(), last_report = last_t, last_status = last_t, last_sec = last_t;
    uint8_t  last_out = 2;
    uint8_t  status_due = 0, config_due = 1;

    while (1) {
        /* 1. LiDAR bytes: forward to the PC and decode */
        if (lrx_overflow) { lrx_overflow = 0; p_idx = 0; }
        while (lrx_tail != lrx_head) {
            uint8_t b = lrx_buf[lrx_tail];
            lrx_tail++;
            usb_put(b);
            if (parse_byte(b)) {                        // between packets: room for our frames
                if (status_due) { send_status(); status_due = 0; }
                if (config_due) { send_config(); config_due = 0; }
            }
        }
        if (U1ERRIRbits.RXFOIF) { U1ERRIRbits.RXFOIF = 0; p_idx = 0; }

        /* 2. team bus */
        team_pump();

        /* 3. once per millisecond */
        uint16_t t = now_ms();
        if (t == last_t) continue;
        last_t = t;
        if ((uint16_t)(t - last_sec) >= 1000u) { last_sec += 1000u; uptime_s++; }

        uint8_t changed = 0;
        command_poll(t, &changed);
        team_rx_poll(t, &changed);
        lidar_ok = (uint8_t)(have_pkt && (uint16_t)(t - last_pkt_ms) < cfg.lidar_timeout_ms);
        button_task(t, &changed);
        if (changed) config_due = 1;

        uint8_t out = obstacle_out();
        if (silent()) {
            last_tx_value = 0xFF;                       // MASTER's lost-board check takes over
        } else if (out != last_out || (uint16_t)(t - last_report) >= cfg.report_ms) {
            team_report(out);
            last_out = out; last_report = t;
        }

        if ((uint16_t)(t - last_status) >= 100u) {
            last_status = t;
            status_due = 1;
        }
        if (!lidar_ok) {                                // no LiDAR stream to fit between
            if (status_due) { send_status(); status_due = 0; }
            if (config_due) { send_config(); config_due = 0; }
        }

        led_task(t);
    }
}
