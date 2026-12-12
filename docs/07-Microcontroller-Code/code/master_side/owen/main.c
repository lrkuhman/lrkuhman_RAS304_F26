
#include <xc.h>
#include <stdint.h>
#include "mcc_generated_files/system/system.h"
#include "lidar_rx.h"                 // LIDAR: LiDAR board link (Landon K.)
#include "motor_link.h"               // MOTOR: drive signal to the motor board (Mimi N.)
#include "spray_link.h"               // SPRAY: commands to the spray board (Tony / Thanh H.)
#include "cliff_link.h"               // CLIFF: cliff sensor board link (Jae H.)

// SPRAY: 1 = spray while printing and driving (LiDAR clear), 0 = only the DOWN spray test
#define SPRAY_WHILE_DRIVING 1

#ifndef _XTAL_FREQ
#define _XTAL_FREQ 64000000UL
#endif

#define LCD_ADDRESS 0x20

// Menu variables
int menu = 0;
int selection = 0;
int pattern = 0;
int printing = 0;


// ========================================
// I2C COMMUNICATION
// ========================================

void I2C_Start(void)
{
    SDA_SetDigitalInput();
    SCL_SetDigitalInput();

    __delay_us(10);

    SDA_SetLow();
    SDA_SetDigitalOutput();

    __delay_us(10);

    SCL_SetLow();
    SCL_SetDigitalOutput();
}

void I2C_Stop(void)
{
    SCL_SetLow();
    SCL_SetDigitalOutput();

    SDA_SetLow();
    SDA_SetDigitalOutput();

    __delay_us(10);

    SCL_SetDigitalInput();

    __delay_us(10);

    SDA_SetDigitalInput();

    __delay_us(10);
}

void I2C_Write(uint8_t data)
{
    for (int i = 0; i < 8; i++)
    {
        if (data & 0x80)
        {
            SDA_SetDigitalInput();
        }
        else
        {
            SDA_SetLow();
            SDA_SetDigitalOutput();
        }

        __delay_us(10);

        SCL_SetDigitalInput();

        __delay_us(10);

        SCL_SetLow();
        SCL_SetDigitalOutput();

        data = data << 1;
    }

    // Acknowledgment clock
    SDA_SetDigitalInput();

    __delay_us(10);

    SCL_SetDigitalInput();

    __delay_us(10);

    SCL_SetLow();
    SCL_SetDigitalOutput();
}


// ========================================
// LCD FUNCTIONS
// ========================================

void LCD_Write(uint8_t data)
{
    I2C_Start();

    I2C_Write(LCD_ADDRESS << 1);
    I2C_Write(data);

    I2C_Stop();
}

void LCD_Write4Bits(uint8_t data)
{
    // Keep the backlight on
    data = data | 0x08;

    LCD_Write(data);

    // Enable pulse
    LCD_Write(data | 0x04);
    LCD_Write(data);

    __delay_us(50);
}

void LCD_Command(uint8_t command)
{
    LCD_Write4Bits(command & 0xF0);
    LCD_Write4Bits((command << 4) & 0xF0);

    __delay_ms(2);
}

void LCD_Character(uint8_t character)
{
    LCD_Write4Bits((character & 0xF0) | 0x01);
    LCD_Write4Bits(((character << 4) & 0xF0) | 0x01);
}

void LCD_Print(const char *text)
{
    int i = 0;

    while (text[i] != '\0')
    {
        LCD_Character(text[i]);
        i++;
    }
}

void LCD_Clear(void)
{
    LCD_Command(0x01);
}

void LCD_SetCursor(int column, int row)
{
    if (row == 0)
    {
        LCD_Command(0x80 + column);
    }
    else if (row == 1)
    {
        LCD_Command(0xC0 + column);
    }
    else if (row == 2)
    {
        LCD_Command(0x94 + column);
    }
    else if (row == 3)
    {
        LCD_Command(0xD4 + column);
    }
}

void LCD_Initialize(void)
{
    __delay_ms(100);

    LCD_Write(0x08);

    __delay_ms(50);

    LCD_Write4Bits(0x30);
    __delay_ms(5);

    LCD_Write4Bits(0x30);
    __delay_ms(5);

    LCD_Write4Bits(0x30);
    __delay_ms(1);

    LCD_Write4Bits(0x20);
    __delay_ms(1);

    LCD_Command(0x28);
    LCD_Command(0x08);
    LCD_Command(0x01);
    LCD_Command(0x06);
    LCD_Command(0x0C);
}


// ========================================
// LIDAR DISPLAY (LiDAR board link, Landon K.)
// ========================================
//
// Main menu      : top-right corner shows the link: 'L' = clear,
//                  '!' = obstacle, '?' = no LiDAR board
// Start Printing : row 2 shows "LIDAR:CLEAR   1250mm" / "LIDAR:OBSTACLE 466mm";
//                  while printing, row 0 shows PAUSED when the path is blocked
// System Status  : row 2 = LiDAR state + closest distance,
//                  row 3 = messages received + time since the last one
// LED1           : flashes on every message from the LiDAR board
// LED2           : on while the robot must stop (obstacle or LiDAR board lost)

char     lidar_row[4][21];              // what is on the LCD now (rows we manage)
uint16_t lidar_refresh_ms = 0;
uint16_t lidar_led_count = 0;
uint16_t lidar_led_ms = 0;

void LIDAR_Display_Reset(void)          // call after a screen is redrawn
{
    for (int r = 0; r < 4; r++)
    {
        lidar_row[r][0] = '\0';
    }
    lidar_refresh_ms = LIDAR_Millis() - 1000;   // refresh on the next pass
}

void LIDAR_Print_Row(int column, int row, const char *text)   // only writes when it changed
{
    int i = 0;
    int same = 1;

    while (text[i] != '\0')
    {
        if (lidar_row[row][i] != text[i]) same = 0;
        i++;
    }
    if (lidar_row[row][i] != '\0') same = 0;
    if (same) return;

    LCD_SetCursor(column, row);
    LCD_Print(text);

    for (i = 0; text[i] != '\0' && i < 20; i++) lidar_row[row][i] = text[i];
    lidar_row[row][i] = '\0';
}

void LIDAR_Number(char *out, uint16_t value, int digits)   // zero-padded number
{
    for (int i = digits - 1; i >= 0; i--)
    {
        out[i] = (char)('0' + value % 10);
        value = value / 10;
    }
}

void LIDAR_Display_Task(void)
{
    uint16_t now = LIDAR_Millis();
    uint8_t  state = LIDAR_State();

    // LEDs: LED1 flashes for each new message, LED2 = must stop
    uint16_t count = LIDAR_MessageCount();
    if (count != lidar_led_count)
    {
        lidar_led_count = count;
        lidar_led_ms = now;
        LED1_SetHigh();
    }
    else if ((uint16_t)(now - lidar_led_ms) >= 30)
    {
        LED1_SetLow();
    }

    if (state == LIDAR_CLEAR) LED2_SetLow();
    else                      LED2_SetHigh();

    // LCD: at most 4 times a second, and only the characters that changed
    if ((uint16_t)(now - lidar_refresh_ms) < 250) return;
    lidar_refresh_ms = now;

    if (menu == 0)                      // main menu: corner indicator
    {
        if (state == LIDAR_CLEAR)         LIDAR_Print_Row(19, 0, "L");
        else if (state == LIDAR_OBSTACLE) LIDAR_Print_Row(19, 0, "!");
        else                              LIDAR_Print_Row(19, 0, "?");
    }
    else if (menu == 2)                 // printing screen
    {
        LIDAR_Print_Row(0, 2, LIDAR_StatusText());

        LIDAR_Print_Row(17, 1, CLIFF_StatusText());    // CLIFF: "C--" clear, "CLF" cliff

        if (printing == 1)
        {
            if (state == LIDAR_CLEAR && CLIFF_Stop())
            {
                LIDAR_Print_Row(0, 0, "PAUSED - CLIFF      ");
                // MOTOR_Run() in the main loop stops the motors
            }
            else if (state == LIDAR_CLEAR)
            {
                LIDAR_Print_Row(0, 0, "PRINTING - DRIVING  ");
                // MOTOR_Run() in the main loop drives the motors
            }
            else if (state == LIDAR_OBSTACLE)
            {
                LIDAR_Print_Row(0, 0, "PAUSED - OBSTACLE   ");
                // MOTOR_Run() in the main loop stops the motors
            }
            else
            {
                LIDAR_Print_Row(0, 0, "PAUSED - NO LIDAR   ");
                // MOTOR_Run() in the main loop stops the motors
            }
        }
    }
    else if (menu == 3)                 // system status screen
    {
        // CLIFF test: live signal from Jae's board, top-right. Bring a surface to / away
        // from her sensor and watch it change.   C:clear = floor seen, C:CLIFF = cliff / no signal
        LIDAR_Print_Row(13, 0, CLIFF_Stop() ? "C:CLIFF" : "C:clear");

        // row 1: LED test hint + the LiDAR board's detection range (UP/DOWN change it)
        char rng[21] = "SEL:TEST  RNG:----mm";
        uint16_t range = LIDAR_RangeMM();
        if (range != 0) LIDAR_Number(&rng[14], range > 9999 ? 9999 : range, 4);
        LIDAR_Print_Row(0, 1, rng);

        char line[21] = "MSG 00000 AGE 0000ms";
        uint16_t age = LIDAR_AgeMs();

        LIDAR_Print_Row(0, 2, LIDAR_StatusText());

        LIDAR_Number(&line[4], count, 5);
        if (age == 0xFFFF || age > 1500)
        {
            // No messages: show what the pins see. "RD1:H RD2:L RAW00000"
            // H = line high (a connected UART idles high), RAW = bytes of any kind
            char diag[21] = "RD1:? RD2:? RAW00000";
            diag[4]  = LIDAR_PinLevel(1) ? 'H' : 'L';
            diag[10] = LIDAR_PinLevel(2) ? 'H' : 'L';
            LIDAR_Number(&diag[15], LIDAR_RawCount(), 5);
            LIDAR_Print_Row(0, 3, diag);
        }
        else
        {
            LIDAR_Number(&line[14], age > 9999 ? 9999 : age, 4);
            LIDAR_Print_Row(0, 3, line);
        }
    }
}


// ========================================
// DISPLAY SELECTED PATTERN
// ========================================

void Display_Pattern(void)
{
    if (pattern == 0)
    {
        LCD_Print("Grid");
    }
    else if (pattern == 1)
    {
        LCD_Print("Stripes");
    }
    else if (pattern == 2)
    {
        LCD_Print("Diamond");
    }
}


// ========================================
// MAIN MENU
// ========================================

void Main_Menu(void)
{
    LCD_Clear();

    LCD_SetCursor(1, 0);
    LCD_Print("Project OpenField");

    LCD_SetCursor(2, 1);
    LCD_Print("Start Printing");

    LCD_SetCursor(2, 2);
    LCD_Print("Select Pattern");

    LCD_SetCursor(2, 3);
    LCD_Print("System Status");

    LCD_SetCursor(0, selection + 1);
    LCD_Print(">");

    LIDAR_Display_Reset();              // LIDAR: link indicator in the corner
}


// ========================================
// PATTERN MENU
// ========================================

void Pattern_Menu(void)
{
    LCD_Clear();

    LCD_SetCursor(3, 0);
    LCD_Print("SELECT PATTERN");

    LCD_SetCursor(2, 1);
    LCD_Print("Grid");

    LCD_SetCursor(2, 2);
    LCD_Print("Stripes");

    LCD_SetCursor(2, 3);
    LCD_Print("Diamond");

    LCD_SetCursor(0, selection + 1);
    LCD_Print(">");
}


// ========================================
// PRINTING MENU
// ========================================

void Print_Menu(void)
{
    LCD_Clear();

    LCD_SetCursor(0, 0);

    if (printing == 0)
    {
        LCD_Print("START PRINTING?");
    }
    else
    {
        LCD_Print("PRINTING (DEMO)");
    }

    LCD_SetCursor(0, 1);
    LCD_Print("Pattern: ");

    Display_Pattern();

    LCD_SetCursor(0, 3);

    if (printing == 0)
    {
        LCD_Print("SEL:GO UP:MTR DN:SPR");
    }
    else
    {
        LCD_Print("BACK TO STOP");
    }

    LIDAR_Display_Reset();              // LIDAR: row 2 shows the LiDAR line
}


// ========================================
// MOTOR TEST (UP on the Start Printing screen)
// Drives the motor board at full speed for 5 s, ignoring the LiDAR,
// so the motors can be checked on their own. BACK stops it early.
// ========================================

void Motor_Test(void)
{
    LCD_Clear();

    LCD_SetCursor(5, 0);
    LCD_Print("MOTOR TEST");

    LCD_SetCursor(0, 1);
    LCD_Print("FULL SPEED FORWARD");

    LCD_SetCursor(0, 3);
    LCD_Print("BACK TO STOP");

    while (BTN_UP_GetValue() == 0);     // wait for UP to be released

    uint16_t start = LIDAR_Millis();
    uint16_t elapsed = 0;
    uint8_t  shown = 0xFF;

    while (elapsed < 5000)
    {
        MOTOR_Run(1);                   // keep the drive signal going
        LED3_SetHigh();

        uint8_t left = (uint8_t)((5000 - elapsed + 999) / 1000);
        if (left != shown)
        {
            shown = left;
            char t[21] = "TIME LEFT: 5 s";
            t[11] = (char)('0' + left);
            LCD_SetCursor(0, 2);
            LCD_Print(t);
        }

        if (BTN_BACK_GetValue() == 0) break;

        elapsed = (uint16_t)(LIDAR_Millis() - start);
    }

    MOTOR_Run(0);                       // stop now (not after the 300 ms timeout)
    LED3_SetLow();

    while (BTN_BACK_GetValue() == 0);   // BACK used to stop: stay on this screen

    Print_Menu();
}


// ========================================
// SPRAY TEST (DOWN on the Start Printing screen)
// Turns the spray board on for 5 s, ignoring the LiDAR, and shows what
// the spray board reports back. BACK stops it early.
// ========================================

static void Spray_Show_Report(void)
{
    uint8_t r = SPRAY_Report();
    LCD_SetCursor(0, 2);
    if (r == SPRAY_REPORT_ON)       LCD_Print("BOARD SAYS: ON      ");
    else if (r == SPRAY_REPORT_OFF) LCD_Print("BOARD SAYS: OFF     ");
    else                            LCD_Print("BOARD: NO REPLY     ");
}

void Spray_Test(void)
{
    LCD_Clear();

    LCD_SetCursor(5, 0);
    LCD_Print("SPRAY TEST");

    LCD_SetCursor(0, 3);
    LCD_Print("BACK TO STOP");

    while (BTN_DOWN_GetValue() == 0);   // wait for DOWN to be released

    uint16_t start = LIDAR_Millis();
    uint16_t elapsed = 0;
    uint8_t  shown = 0xFF;
    uint8_t  shown_r = 0xFF;

    while (elapsed < 5000)
    {
        SPRAY_Set(1);                   // keep the spray command going
        LED4_SetHigh();

        uint8_t left = (uint8_t)((5000 - elapsed + 999) / 1000);
        if (left != shown)
        {
            shown = left;
            char t[21] = "TIME LEFT: 5 s";
            t[11] = (char)('0' + left);
            LCD_SetCursor(0, 1);
            LCD_Print(t);
        }

        if (SPRAY_Report() != shown_r)
        {
            shown_r = SPRAY_Report();
            Spray_Show_Report();
        }

        if (BTN_BACK_GetValue() == 0) break;

        elapsed = (uint16_t)(LIDAR_Millis() - start);
    }

    SPRAY_Set(0);                       // stop now (not after the 300 ms timeout)
    LED4_SetLow();

    LCD_SetCursor(0, 1);
    LCD_Print("SPRAY OFF           ");

    // Show the board's reply for 1.5 s so the OFF can be seen
    start = LIDAR_Millis();
    shown_r = 0xFF;
    while ((uint16_t)(LIDAR_Millis() - start) < 1500)
    {
        SPRAY_Set(0);
        if (SPRAY_Report() != shown_r)
        {
            shown_r = SPRAY_Report();
            Spray_Show_Report();
        }
    }

    while (BTN_BACK_GetValue() == 0);   // BACK used to stop: stay on this screen

    Print_Menu();
}


// ========================================
// SYSTEM STATUS MENU
// ========================================

void Status_Menu(void)
{
    LCD_Clear();

    LCD_SetCursor(0, 0);
    LCD_Print("SYSTEM STATUS");

    // LIDAR: row 1 = "SEL:TEST  RNG:0500mm" (filled in by LIDAR_Display_Task)

    // LIDAR: rows 2 and 3 show the LiDAR link (filled in by LIDAR_Display_Task)
    LIDAR_Display_Reset();
}


// ========================================
// LED TEST
// ========================================

void LED_Test(void)
{
    LCD_Clear();

    LCD_SetCursor(6, 0);
    LCD_Print("LED TEST");

    LCD_SetCursor(0, 1);
    LCD_Print("Testing LED 1");

    LED1_SetHigh();
    __delay_ms(500);
    LED1_SetLow();


    LCD_SetCursor(0, 1);
    LCD_Print("Testing LED 2");

    LED2_SetHigh();
    __delay_ms(500);
    LED2_SetLow();


    LCD_SetCursor(0, 1);
    LCD_Print("Testing LED 3");

    LED3_SetHigh();
    __delay_ms(500);
    LED3_SetLow();


    LCD_SetCursor(0, 1);
    LCD_Print("Testing LED 4");

    LED4_SetHigh();
    __delay_ms(500);
    LED4_SetLow();


    // Turn on all four LEDs

    LCD_SetCursor(0, 1);
    LCD_Print("Testing All LEDs");

    LED1_SetHigh();
    LED2_SetHigh();
    LED3_SetHigh();
    LED4_SetHigh();

    __delay_ms(1000);


    // Turn off all four LEDs

    LED1_SetLow();
    LED2_SetLow();
    LED3_SetLow();
    LED4_SetLow();


    // Display completion message

    LCD_Clear();

    LCD_SetCursor(6, 0);
    LCD_Print("LED TEST");

    // LIDAR: same pattern on the LiDAR board's LEDs (red DBG, green LIDAR)

    LCD_SetCursor(0, 1);

    if (LIDAR_Send('T'))
    {
        LCD_Print("LiDAR LED: RED      ");
        __delay_ms(500);

        LCD_SetCursor(0, 1);
        LCD_Print("LiDAR LED: GREEN    ");
        __delay_ms(500);

        LCD_SetCursor(0, 1);
        LCD_Print("LiDAR LEDs: BOTH    ");
        __delay_ms(1000);
    }
    else
    {
        LCD_Print("LiDAR: NOT FOUND    ");
        __delay_ms(1000);
    }

    LCD_Clear();

    LCD_SetCursor(6, 0);
    LCD_Print("LED TEST");

    LCD_SetCursor(3, 2);
    LCD_Print("TEST COMPLETE");

    __delay_ms(1000);

    Status_Menu();
}


// ========================================
// UPDATE SELECTION ARROW
// ========================================

void Update_Arrow(void)
{
    LCD_SetCursor(0, 1);
    LCD_Print(" ");

    LCD_SetCursor(0, 2);
    LCD_Print(" ");

    LCD_SetCursor(0, 3);
    LCD_Print(" ");

    LCD_SetCursor(0, selection + 1);
    LCD_Print(">");
}


// ========================================
// MAIN PROGRAM
// ========================================

int main(void)
{
    SYSTEM_Initialize();

    LIDAR_Initialize();                 // LIDAR: UART2 RX on RD1/RD2, 1 ms timer, interrupts on

    MOTOR_Initialize();                 // MOTOR: RD3 drive signal to the motor board

    SPRAY_Initialize();                 // SPRAY: UART1 to the spray board (TX RC5, RX RC4)

    CLIFF_Initialize();                 // CLIFF: signal from the cliff board on RF0

    PULLUP_POWER_SetHigh();

    LCD_Initialize();

    Main_Menu();

    while (1)
    {
        LIDAR_Display_Task();           // LIDAR: LCD + LEDs from the LiDAR board

        // MOTOR: drive only while printing AND the LiDAR says the path is clear AND
        // the cliff sensors see floor. An obstacle, a cliff, a lost LiDAR or cliff
        // board (once heard) or BACK stops the motors.
        MOTOR_Run(printing == 1 && LIDAR_State() == LIDAR_CLEAR && !CLIFF_Stop());

        if (MOTOR_Running()) LED3_SetHigh();    // LED3 = motors driving
        else                 LED3_SetLow();

        // SPRAY: mark the floor only while printing AND the LiDAR says the path is clear
        SPRAY_Set(SPRAY_WHILE_DRIVING && printing == 1 && LIDAR_State() == LIDAR_CLEAR && !CLIFF_Stop());

        if (SPRAY_Commanded()) LED4_SetHigh();  // LED4 = spraying
        else                   LED4_SetLow();

        // UP BUTTON

        if (BTN_UP_GetValue() == 0)
        {
            if (menu == 3)
            {
                LIDAR_Send('+');            // LIDAR: longer detection range
            }
            else if (menu == 2 && printing == 0)
            {
                Motor_Test();               // MOTOR: 5 s full-speed test
            }
            else if (menu == 0 || menu == 1)
            {
                if (selection > 0)
                {
                    selection--;
                    Update_Arrow();
                }
            }

            while (BTN_UP_GetValue() == 0);
        }


        // DOWN BUTTON

        if (BTN_DOWN_GetValue() == 0)
        {
            if (menu == 3)
            {
                LIDAR_Send('-');            // LIDAR: shorter detection range
            }
            else if (menu == 2 && printing == 0)
            {
                Spray_Test();               // SPRAY: 5 s spray test
            }
            else if (menu == 0 || menu == 1)
            {
                if (selection < 2)
                {
                    selection++;
                    Update_Arrow();
                }
            }

            while (BTN_DOWN_GetValue() == 0);
        }


        // SELECT BUTTON

        if (BTN_SELECT_GetValue() == 0)
        {
            if (menu == 0)
            {
                if (selection == 0)
                {
                    menu = 2;
                    Print_Menu();
                }
                else if (selection == 1)
                {
                    menu = 1;
                    selection = pattern;
                    Pattern_Menu();
                }
                else if (selection == 2)
                {
                    menu = 3;
                    Status_Menu();
                }
            }
            else if (menu == 1)
            {
                pattern = selection;

                menu = 0;
                selection = 1;

                Main_Menu();
            }
            else if (menu == 2)
            {
                printing = 1;

                // Future motor start signal

                Print_Menu();
            }
            else if (menu == 3)
            {
                LED_Test();
            }

            while (BTN_SELECT_GetValue() == 0);
        }


        // BACK BUTTON

        if (BTN_BACK_GetValue() == 0)
        {
            printing = 0;

            // Future motor stop signal

            menu = 0;
            selection = 0;

            Main_Menu();

            while (BTN_BACK_GetValue() == 0);
        }
    }
}
