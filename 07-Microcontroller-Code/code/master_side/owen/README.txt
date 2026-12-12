LiDAR board <-> MASTER board (Owen C.) link
===========================================

WIRING (Owen's LiDAR signal pins are RD1 / RD2)
  LiDAR J3 pin 2 (UART_OUT, RB0)  ->  MASTER RD1 or RD2
  LiDAR J3 pin 1 (UART_IN,  RB1)  <-  the other one of RD1 / RD2
  LiDAR J3 pin 8 (GND)            --  MASTER GND
  The two signal wires can go either way round: the MASTER listens on RD1,
  switches to RD2 if nothing arrives, and only starts transmitting on the
  other pin once it hears the LiDAR board (so two TX pins never fight).
  Fit JP4 and JP5 on the LiDAR board.
  J3 pin 1 is next to the triangle on the silkscreen; pin 2 is beside it in
  the other row; pin 8 is diagonally opposite pin 1.

PROTOCOL  (UART, 9600 baud, 8N1, 3.3 V logic)
  LiDAR -> MASTER: one line every 100 ms, and immediately when the flag changes

      "F,DDDD,RRRR\n"  F    = 1 obstacle (stop) / 0 path clear
                       DDDD = closest point in front of the robot (inside the
                              detection cone), mm, 4 digits, 9999 = nothing
                       RRRR = the LiDAR board's detection range, mm
      e.g. "1,0466,0500\n"  obstacle 466 mm away, range 500 mm

  If the LiDAR itself stops working the board sends "1,9999,RRRR\n" (fail-safe).
  MASTER treats no valid line for 1 s as "LiDAR board lost" (PR-14) and stops.

  MASTER -> LiDAR: single characters
      'T'  LED test on the LiDAR board: red 0.5 s, green 0.5 s, both 1 s
      '+'  next longer detection range preset  (presets 300/500/800/1200 mm)
      '-'  next shorter detection range preset
      The LiDAR board's red LED blinks the preset number (1-4) after a change.

MOTOR BOARD (Mimi N.) LINK
  Wiring: MASTER RD3  ->  Motor board RC7, plus GND.
  While the robot should drive, RD3 toggles every 5 ms (100 Hz square wave).
  The motor board drives both motors forward only while the toggling keeps
  arriving; a still line for 150 ms (stop, loose cable, MASTER reset) = stop.
  RD3 is open-drain and the motor board uses its weak pull-up, so the two
  boards can run at different logic voltages.
  The MASTER drives only while PRINTING and the LiDAR reports CLEAR:
  an obstacle, a lost LiDAR board or BACK stops the motors. LED3 = driving.
  MOTOR TEST: on the Start Printing screen (before SELECT), press UP to drive
  the motors at full speed for 5 s, ignoring the LiDAR. BACK stops it early.
  Files: motor_link.c / motor_link.h (Owen), ../mimi/Motor_Board_MN.X (Mimi).

OWEN'S PROJECT WITH THE LIDAR ADDED:  RAS304_PCB.X
  Owen's project from his website (RAS304_PCB.zip) with:
    lidar_rx.c / lidar_rx.h  new: UART2 on RD1/RD2, message parser, commands,
                             1 s lost-board timeout, 1 ms timer, interrupt routine
    main.c                   Owen's code with the LiDAR added (search "LIDAR"):
      - Main menu      top-right corner: L = clear, ! = obstacle, ? = no LiDAR board
      - Start Printing row 3: "LIDAR:CLEAR   1250mm" / "LIDAR:OBSTACLE 466mm"
                       while printing, row 1 shows PAUSED - OBSTACLE / PAUSED - NO LIDAR
                       (marked spots for the future motor stop/resume signals)
      - System Status  row 2: "SEL:TEST  RNG:0500mm"  (LiDAR detection range)
                       UP / DOWN = longer / shorter LiDAR range
                       SELECT    = LED test: Owen's 4 LEDs, then the LiDAR
                                   board's red, green, both (same pattern)
                       row 3: LiDAR state + distance
                       row 4: "MSG 01234 AGE 0045ms" = messages received and
                       time since the last one (proves data is arriving)
                       with no signal, row 4 shows "RD1:H RD2:L RAW00000":
                       pin levels (H = a connected UART line, idles high) and
                       the count of all bytes received, valid or not
                       (the Pattern line moved off this screen to make room)
      - LED1           flashes on every message from the LiDAR board
      - LED2           on while the robot must stop (obstacle or LiDAR board lost)
    nbproject/configurations.xml  lidar_rx.c/.h added to the project
  Builds with XC8 v3.10 (MPLAB X v6.35): no errors.
  RAS304_PCB_with_LiDAR.hex = the built file (drag onto the CURIOSITY drive).

  In motor code use:
      if (LIDAR_Obstacle()) { stop }        // 1 = obstacle OR board lost
      uint16_t mm = LIDAR_DistanceMM();     // closest point ahead, 9999 = none

SPRAY BOARD (Tony / Thanh H.) LINK
  Wiring (Owen's "Landon_UART1" header, RC4/RC5, free since the LiDAR uses RD1/RD2):
    MASTER RF3 (UART1 TX)  ->  Spray J2 pin 7 (Spray RX, RC3)   TESTED WORKING
      (Owen's PCB routes the Landon_UART1 header pin to RF3, not RC5 as the
       schematic shows. The same TX also goes out on RC5 and on RF0 = USB COM port.)
    MASTER RC4 (UART1 RX)  <-  Spray J2 pin 5 (Spray TX, RC2)   status replies (optional)
    MASTER GND             --  Spray J2 pin 8 (GND)
  RC5 is open-drain (the spray board's pull-up makes the high), so the MASTER can
  run at 5 V while the spray board runs at 3.3 V.
  UART 9600 8N1. MASTER -> Spray: '1' = spray on (repeated every 200 ms while
  spraying), '0' = off (sent 3 times), '?' = status (once a second).
  The spray board stops by itself if no '1' arrives for 1 s (fail-safe, PR-12).
  Spray -> MASTER: the spray board's text status lines, shown as BOARD SAYS: ON/OFF.
  The MASTER sprays only while PRINTING and the LiDAR reports CLEAR
  (SPRAY_WHILE_DRIVING in main.c, set it to 0 to turn this off). LED4 = spraying.
  SPRAY TEST: on the Start Printing screen (before SELECT), press DOWN to spray
  for 5 s, ignoring the LiDAR. BACK stops it early.
  Spray board firmware: ../tony/Spray_Board_TH (Tony's code with UART_RX_FROM_MASTER = 1
  and the 1 s keep-alive timeout added). Files here: spray_link.c / spray_link.h.

CLIFF BOARD (Jae / Jaedyn H.) SIGNAL
  Wiring (straight to the pins of Owen's Curiosity Nano; his PCB headers do not
  match his schematic, so do not trust the "Jae_UART1" header):
    Cliff RD2 (J2 pin 1 on Jae's schematic)  ->  MASTER RF0
    Cliff J2 pin 8 (GND)                     --  MASTER GND
  One wire, one direction. Both Curiosity Nanos at 5 V logic. No UART.
  Signal: RD2 HIGH = cliff (STOP), RD2 LOW = floor seen. For now Jae's board drives
  it from the RIGHT sensor only (MASTER_USES_LEFT_SENSOR = 0 in her newmain.c).
  The MASTER's RF0 has its weak pull-up on, so an unplugged, unpowered or still
  starting Cliff board reads HIGH = stop (fail-safe), and the level must hold for
  5 ms. While a cliff is signalled the MASTER stops the motors and the spray.
  CLIFF TEST: Main menu -> System Status. The top-right corner shows the live signal:
      C:clear  floor seen      C:CLIFF  cliff, or no signal from the Cliff board
  Move a surface close to / away from Jae's right sensor and watch it change.
  Start Printing screen: right of row 2 shows  C--  clear   CLF  cliff / no signal,
  and row 1 reads "PAUSED - CLIFF" while the robot is stopped for it.
  Bench tests without the Cliff board: set CLIFF_ENABLED to 0 in cliff_link.h
  (the UP motor test and DOWN spray test ignore the cliff signal anyway).
  Cliff board firmware: ../jae/Cliff_Sensor_Project_JH.X (Jae's MCC project, newmain.c
  with two additions for the RD2 signal; hex: ../jae/Cliff_Board_JH.hex).
  Files here: cliff_link.c / cliff_link.h.
