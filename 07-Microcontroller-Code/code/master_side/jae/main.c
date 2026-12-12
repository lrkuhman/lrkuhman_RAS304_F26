
#include "mcc_generated_files/system/system.h"
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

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

// Which sensors drive the signal to the MASTER (RD2). The left sensor is not
// used for now (its LED does not respond yet), so only the right one counts.
#define MASTER_USES_LEFT_SENSOR  0
#define MASTER_USES_RIGHT_SENSOR 1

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

// Convert ADC to millivolts
uint32_t ADC_To_mV(uint16_t adcValue)
{
    return ((uint32_t)adcValue * VREF_MV)
           / ADC_MAX;
}

void main(void)
{
    SYSTEM_Initialize();

    // RA0: Left phototransistor
    TRISAbits.TRISA0 = 1;
    ANSELAbits.ANSELA0 = 1;

    // RA1: Right phototransistor
    TRISAbits.TRISA1 = 1;
    ANSELAbits.ANSELA1 = 1;

    // RA3 and RA4 unused
    // IR emitters externally powered
    TRISAbits.TRISA3 = 1;
    TRISAbits.TRISA4 = 1;

    // RA5: Yellow LED - Left sensor
    ANSELAbits.ANSELA5 = 0;
    LATAbits.LATA5 = 0;
    TRISAbits.TRISA5 = 0;

    // RA6: Red LED - Right sensor
    ANSELAbits.ANSELA6 = 0;
    LATAbits.LATA6 = 0;
    TRISAbits.TRISA6 = 0;

    // RA7 unused - No switch
    TRISAbits.TRISA7 = 1;

    // RD2: cliff signal to the MASTER board (Owen's RF0).
    // HIGH = cliff on a sensor in use (stop), LOW = floor seen (right sensor only for now).
    // Starts HIGH until the first reading says SAFE (fail-safe).
    ANSELDbits.ANSELD2 = 0;
    LATDbits.LATD2 = 1;
    TRISDbits.TRISD2 = 0;

    // Enable ADC
    ADCON0bits.ADON = 1;

    // Startup LED test
    LATAbits.LATA5 = 1;
    LATAbits.LATA6 = 1;

    __delay_ms(500);

    LATAbits.LATA5 = 0;
    LATAbits.LATA6 = 0;

    uint16_t printCount = 0;

    printf("\r\n");
    printf("============================\r\n");
    printf("DUAL CLIFF DETECTION SYSTEM\r\n");
    printf("SYSTEM ON - AUTOMATIC MODE\r\n");
    printf("NEW SENSOR CALIBRATION\r\n");
    printf("LEFT THRESHOLD: 1.530 V\r\n");
    printf("RIGHT THRESHOLD: 2.000 V\r\n");
    printf("============================\r\n");

    while (1)
    {
        // Read left sensor - RA0
        uint16_t leftADC = Average_ADC(0x00);

        // Read right sensor - RA1
        uint16_t rightADC = Average_ADC(0x01);

        // Convert ADC readings to voltage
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

        // RD2 signals the MASTER: HIGH = a cliff on a sensor that is in use
        LATDbits.LATD2 = (MASTER_USES_LEFT_SENSOR && leftUnsafe) ||
                         (MASTER_USES_RIGHT_SENSOR && rightUnsafe);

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

            printf("============================\r\n");
        }

        // Fast detection loop
        __delay_ms(2);
    }
}
