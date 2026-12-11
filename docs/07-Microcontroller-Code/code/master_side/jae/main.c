/*
 * OpenField Cliff Detection Subsystem - Jaedyn H.
 * Firmware for the PIC18F57Q43 Curiosity Nano (MPLAB X + XC8)
 *
 * Jae's working cliff code (new sensor calibration, two TCRT5000 sensors,
 * LEDs and PuTTY report unchanged), made standalone (no MCC needed) with one
 * output added for Owen's MASTER board (added by Landon K.).
 *
 * Pin map (from Jae's schematic)
 * ------------------------------
 *   RA0 = left  phototransistor (ADC)      RA5 = yellow LED (left cliff)
 *   RA1 = right phototransistor (ADC)      RA6 = red LED    (right cliff)
 *   RD2 = cliff signal to the MASTER (J2 pin 1 on the schematic) -> MASTER RF0
 *   J2 pin 8 = GND (must be joined to the MASTER's GND)
 *   RF0 = UART2 TX -> Curiosity Nano USB COM port (PuTTY report, 115200 baud)
 *
 * MASTER signal: a plain digital level on RD2, one way (the MASTER sends nothing):
 *     RD2 HIGH = cliff detected on the left or right side (the robot must stop)
 *     RD2 LOW  = both sensors see floor
 *   RD2 is HIGH from power-up until the first reading shows both sides SAFE, and
 *   the MASTER's weak pull-up also reads an unplugged or powered-off board as
 *   HIGH, so every failure stops the robot.
 *
 * PuTTY: the report Jae had is now on UART2 at 115200 baud (it was MCC printf).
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
#include <stdio.h>

#define _XTAL_FREQ 64000000UL

// ADC configuration
#define VREF_MV 5000UL
#define ADC_MAX 4095UL

// NEW LEFT SENSOR CALIBRATION - RA0
#define LEFT_UNSAFE 1530UL
#define LEFT_SAFE   1550UL

// NEW RIGHT SENSOR CALIBRATION - RA1
#define RIGHT_UNSAFE 2000UL
#define RIGHT_SAFE   2020UL

bool leftUnsafe = true;
bool rightUnsafe = true;

// ------------------------------------------------------------------
//  UART2: PuTTY report over the Nano's USB COM port (printf goes here)
// ------------------------------------------------------------------
void putch(char c)
{
    while (U2FIFObits.TXBF);
    U2TXB = (uint8_t)c;
}

static void debug_uart_init(void)
{
    ANSELFbits.ANSELF0 = 0;
    LATFbits.LATF0 = 1;
    TRISFbits.TRISF0 = 0;
    RF0PPS = 0x23;                          // RF0 <- UART2 TX

    // 115200 baud: 64 MHz / (4 x (138 + 1)) = 115108
    U2CON1 = 0x00;
    U2BRGL = 138;
    U2BRGH = 0;
    U2CON0 = 0xA0;                          // BRGS = 1, TX on, async 8-bit
    U2CON1 = 0x80;                          // UART on
}

// ------------------------------------------------------------------
//  ADC (Jae's code)
// ------------------------------------------------------------------

// Fast ADC reading
uint16_t Read_ADC(uint8_t channel)
{
    ADPCH = channel;

    __delay_us(100);

    ADCON0bits.GO = 1;

    while (ADCON0bits.GO);

    return ((uint16_t)ADRESH << 8) | ADRESL;
}

// Average four ADC readings
uint16_t Average_ADC(uint8_t channel)
{
    uint32_t total = 0;

    for (uint8_t i = 0; i < 4; i++)
    {
        total += Read_ADC(channel);
    }

    return (uint16_t)(total / 4);
}

// Convert ADC reading to millivolts
uint32_t ADC_To_mV(uint16_t adcValue)
{
    return ((uint32_t)adcValue * VREF_MV)
           / ADC_MAX;
}

void main(void)
{
    // Was MCC SYSTEM_Initialize(): ADC on, right-justified, ADCRC clock, VREF = VDD (5 V)
    ADCON0 = 0x14;                          // FM = 1 (right justified), CS = 1 (ADCRC)
    ADREF = 0x00;                           // VREF+ = VDD, VREF- = VSS

    debug_uart_init();

    // RD2: cliff signal to the MASTER. HIGH = cliff / not ready (fail-safe), LOW = clear
    ANSELDbits.ANSELD2 = 0;
    LATDbits.LATD2 = 1;
    TRISDbits.TRISD2 = 0;

    // RA0: Left phototransistor input
    TRISAbits.TRISA0 = 1;
    ANSELAbits.ANSELA0 = 1;

    // RA1: Right phototransistor input
    TRISAbits.TRISA1 = 1;
    ANSELAbits.ANSELA1 = 1;

    // RA3 and RA4 unused
    // Infrared LEDs externally powered
    TRISAbits.TRISA3 = 1;
    TRISAbits.TRISA4 = 1;

    // RA5: Yellow LED output
    ANSELAbits.ANSELA5 = 0;
    LATAbits.LATA5 = 0;
    TRISAbits.TRISA5 = 0;

    // RA6: Red LED output
    ANSELAbits.ANSELA6 = 0;
    LATAbits.LATA6 = 0;
    TRISAbits.TRISA6 = 0;

    // RA7 unused - No switch
    TRISAbits.TRISA7 = 1;

    // Enable ADC
    ADCON0bits.ADON = 1;

    // Startup LED verification
    LATAbits.LATA5 = 1;
    LATAbits.LATA6 = 1;

    __delay_ms(500);

    LATAbits.LATA5 = 0;
    LATAbits.LATA6 = 0;

    // PuTTY reporting counter
    uint16_t printCount = 0;

    printf("\r\n");
    printf("============================\r\n");
    printf("DUAL CLIFF DETECTION SYSTEM\r\n");
    printf("SYSTEM ON - AUTOMATIC MODE\r\n");
    printf("HIGH SPEED DETECTION\r\n");
    printf("NEW SENSOR CALIBRATION\r\n");
    printf("LEFT THRESHOLD: 1.530 V\r\n");
    printf("RIGHT THRESHOLD: 2.000 V\r\n");
    printf("MASTER SIGNAL: RD2 HIGH = CLIFF\r\n");
    printf("============================\r\n");

    while (1)
    {
        // Read left sensor - RA0
        uint16_t leftADC = Average_ADC(0x00);

        // Read right sensor - RA1
        uint16_t rightADC = Average_ADC(0x01);

        // Convert ADC readings to millivolts
        uint32_t leftMV = ADC_To_mV(leftADC);
        uint32_t rightMV = ADC_To_mV(rightADC);

        // LEFT SENSOR DETECTION
        if (leftMV < LEFT_UNSAFE)
        {
            leftUnsafe = true;
        }
        else if (leftMV >= LEFT_SAFE)
        {
            leftUnsafe = false;
        }

        // RIGHT SENSOR DETECTION
        if (rightMV < RIGHT_UNSAFE)
        {
            rightUnsafe = true;
        }
        else if (rightMV >= RIGHT_SAFE)
        {
            rightUnsafe = false;
        }

        // RA0 controls yellow LED on RA5
        LATAbits.LATA5 = leftUnsafe;

        // RA1 controls red LED on RA6
        LATAbits.LATA6 = rightUnsafe;

        // Signal to the MASTER on RD2: HIGH = a cliff on either side
        LATDbits.LATD2 = (leftUnsafe || rightUnsafe);

        // Slow PuTTY reporting
        printCount++;

        if (printCount >= 650)
        {
            printCount = 0;

            // LEFT SENSOR INFORMATION
            printf("\r\nLEFT SENSOR - RA0\r\n");

            printf("ADC: %u / 4095\r\n",
                   (unsigned int)leftADC);

            printf("Voltage: %lu.%03lu V\r\n",
                   leftMV / 1000UL,
                   leftMV % 1000UL);

            printf("Status: %s\r\n",
                   leftUnsafe ? "UNSAFE" : "SAFE");

            printf("Yellow LED RA5: %s\r\n",
                   leftUnsafe ? "ON" : "OFF");

            // RIGHT SENSOR INFORMATION
            printf("\r\nRIGHT SENSOR - RA1\r\n");

            printf("ADC: %u / 4095\r\n",
                   (unsigned int)rightADC);

            printf("Voltage: %lu.%03lu V\r\n",
                   rightMV / 1000UL,
                   rightMV % 1000UL);

            printf("Status: %s\r\n",
                   rightUnsafe ? "UNSAFE" : "SAFE");

            printf("Red LED RA6: %s\r\n",
                   rightUnsafe ? "ON" : "OFF");

            printf("MASTER signal RD2: %s\r\n",
                   (leftUnsafe || rightUnsafe) ? "HIGH (CLIFF)" : "LOW (CLEAR)");

            printf("============================\r\n");
        }

        // Fast detection loop
        __delay_ms(2);
    }
}
