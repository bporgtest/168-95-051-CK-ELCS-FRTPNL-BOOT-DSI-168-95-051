/*  BOOT.C  -  2/11/04
|=========================================================================
|
|  BOOT.C  - Boot Code for ELCC Front Panel (FPB)
| 
|  This routine handles the BOOTUP and transfer to application code.
|  It will:
|     1)  If ROTSW is 9, then wakeup in BOOT menu.
|     2)  Else if application checksum is OK, then run it.
|     3)  Boot Menu supports these options:
|          a) erase application FLASH area
|          b) Load HEX file to application area
|          c) set CHECKSUM value
|          d) display CHECKSUM status
|          f) Run App Code
|     4)  App can also get back into BOOT menu by jumping to
|         addr 0x00AB.
|
|  The application code must be setup to start at APP_BASE (0x1000).  This
|  can be handled by:
|     a)  Added linker command line option:   CODE(0x1000-0xFBFF)
|         Set range to agree with start and end values.
|     b)  Move interrupt vectors by adding Compiler option:  IV(0x1000)
|     c)  Move reset jump vector in startup.A51
|                         CSEG    AT      0x1000     
|         ?C_STARTUP:     LJMP    STARTUP1
|
|  To build HEX file, after building normal OMF file, from a command line prompt:
|      C:\KEIL\C51\BIN\OH51  {app}.omf
|  where {app}.omf is the name of the applications OMF file.   This will produce
|  a file with the same base name {app}.HEX.
|
|  A checksum value can be appended to the HEX file using the LCHEX.EXE utility or
|  it can be set using the 'C' command of this boot rom menu, after loading the
|  HEX file.   Note that if this checksum is NEVER set, and remains 0xFFFF, then
|  the BOOT rom will also allow this as valid and run the app.   This allows 
|  loading the application with the normal CYGNAL IDE and JTAG pod instead of 
|  hex loading.    Once the code is finalized, then the checksum should be 
|  set and documented.
|   
|  BOOT Loader code uses hardware register bit flag TB80 (TCON0.4) for it's own
|  use.   Application should either clear this flag to 0.   This precludes 
|  the use of 9-bit UART modes.
|
| 
|  Routines in this module:
|   MAIN()  -  main loop
|   ERASE_FLASH() - erase application area of FLASH
|   HEX_LOAD() - load one HEX record into FLASH
|   INIT() - system initialization
|   TIMER0_ISR()  -  Timer 0 interrupt service routine
|   DELAY() -  delay 10msec x N 
|   VERIFY_APP_CKSUM() -  compute checksum of application code bank
|   SET_APP_CKSUM() -  compute and store APP checksum bytes
|   CHK_APP()  -  check for erased FLASH
|   RUN_APP() - launch application code
|   SHOW_VERS()  - print program version string on debug port
|   HEXBYTE() - return next HEX BYTE value from character stream 
|   HEXNIB() - return next HEX NIBBLE value from character stream 
|   VERIFY_BOOT_CKSUM() -  compute checksum of BOOT code bank
|   SET_BOOT_CKSUM() -  compute and store BOOT checksum bytes
|   FLASH_UNLOCKED() - check if flash is currently unlocked
|
|
|  Tools:  Keil C51 compiler 
|
|  From TM Boot  7/21/2010
|========================================================================= 
*/

#include "compiler_defs.h"    // Compiler macros
#include "C8051F560_defs.h"   // Register Defines

#include <ctype.h>       // isprint()
#include <stdio.h>       // printf...
#include "uart.h"        // Uart routines

#define BOOT_C           // We are inside BOOT.C
#include "boot.h"        // global defines
#undef BOOT_C

#include "uart.h"     // comm routines





/*** Global Variables ***/
bit  task_flg;
bit  boot_cksum_ok;
bit  app_cksum_ok;
bit  autorun;
BYTE  timer;    /* 1.0 msec tick timer  */
WORD  lock_key;    /* lock key, must be AA55 to execute flash operations */

/*
|----------------------------------------------------
|   MAIN() - main loop task
|----------------------------------------------------
*/
void main (void) 
{
    BYTE sec_scaler;
    bit app_found;     // 1=APP code area non-blank
    char c;
    BYTE led_cnt;


    lock_key = 0;      // Lockout flash operations
    /* TB80 (in UART0 reg) is set when we re-enter BOOT rom from application 
     | and restricts us from AUTORUN mode.
     */
    if(TB80)
       autorun = 0;
    else
       autorun = 1;

    init();                             // Init
    show_vers();


#if !USE_REVB_PCB
    // REV A PCB - If BLINK_LED (TP11) is tied low - then stop in monitor
    if(BLINK_LED_N == 0) {
        autorun = 0;
    }
#endif

    /* turn ON LED for 1/2 second */    
    BLINK_LED_N = 0;   /* ON */
//    delay(50);         /* delay 500msec */
//    BLINK_LED_N = 1;   /* OFF */

    /* Check BOOT checksum */
    boot_cksum_ok = verify_boot_cksum();

    /* look for APP at APP_BASE */
    if(chk_app()){
        printf("\nApp @%04Xh ", APP_BASE);
        app_found = 1;
        if(verify_app_cksum())
           app_cksum_ok = 1;
        else
           app_cksum_ok = 0;
    } 
    else{
        printf("\nNo App @%04Xh ", APP_BASE);
        app_found = 0;
        app_cksum_ok = 0;
    }

    // Tie BLINK LED (TP11) low to force Boot Mode
    // Show state of LED pin
    printf("\nAutorun: %bX", (BYTE)autorun);
#if USE_REVB_PCB
    printf("\nDIPSW: %bXh", dipsw);
#endif

    /* Automatically Launch APP if everything is OK to go */
    if( !(dipsw & DIPSW4)  /* DIPSW4 = ON */
       && app_cksum_ok 
       && boot_cksum_ok 
       && autorun){
        run_app();
    }        
    printf("\n?-for menu\n");    

    /* Otherwise run BOOT menu */
    while (1){
        MAIN_BLIP = 1;

        if(task_flg){   /* every 10msec */
//            MAIN_BLIP = 1;
            task_flg = 0;
            sec_scaler++;
            if(sec_scaler >= led_cnt){
                sec_scaler = 0;
                if(BLINK_LED_N){
                    BLINK_LED_N = 0;   /* ON */
                    led_cnt = 5;     /* stay ON for 50msec */
                }
                else{
                    BLINK_LED_N = 1;  /* OFF */
                    if(boot_cksum_ok && app_cksum_ok)
                        led_cnt = 95;   /* stay off for 950msec (slow blink) */
                    else
                        led_cnt = 20;   /* fast blink (200msec off) */
                }
            }
        }
         
        c = if_getkey();  /* get character (if available) */
        if(c){
            switch(toupper(c)){
                case '?':  /* menu */
                    show_vers();
                    printf("\n E - Erase app FLASH"); 
                    printf("\n B - set BOOT checksum");
                    printf("\n C - set app CHECKSUM");
                    printf("\n G - Go to APP");
                    printf("\n L - Lock/Unlock Flash Cmds");
                    printf("\n V - Verify app checksum");
                    printf("\n : - Load app HEX record");
                    putchar('\n');
                    break;

                case 'B':
                    if(flash_unlocked()){
                        printf("\nOK to Write BOOT checksum (Y/N): ");
                        c = getchar();
                        if(c == 'Y' || c == 'y')
                            set_boot_cksum();
                    }
                    putchar('\n');
                    break;

                case 'C':
                    if(flash_unlocked()){
                        printf("\nOK to Write APP checksum (Y/N): ");
                        c = getchar();
                        if(c == 'Y' || c == 'y')
                            set_app_cksum();
                    }
                    putchar('\n');
                    break;

                case 'E':  /* erase FLASH */
                    if(flash_unlocked()){
                        printf("\nOK to erase application in FLASH? (Y/N): ");
                        c = getchar();
                        if(c == 'Y' || c == 'y'){
                            printf("\nErasing Flash...");
                            while(tx_busy){};  /* wait for message to send. */
                            erase_flash();
                            printf(" done.");
                        }
                    }
                    putchar('\n');
                    break;

                case 'G':
                    run_app();
                    break;

                case 'L':
                    printf("\nFlash Commands: ");
                    if(lock_key == 0xAA55){
                        lock_key = 0;   /* lock */
#if !USE_REVB_PCB
                        VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#endif
                        printf("Locked\n");
                    }
                    else{
                        lock_key = 0xAA55;
#if !USE_REVB_PCB
                        VDM0CN = 0xA0;    /* VDMEN = 1, VDMLVL=1 Vrst-high=2.3V  */
#endif
                        printf("Unlocked\n");
                    }
                    break;

                case 'V':  /* verify Checksum */
                    boot_cksum_ok = verify_boot_cksum();
                    printf("\nAPP");
                    app_cksum_ok = verify_app_cksum();
                    putchar('\n');
                    break;

                case ':':  /* load HEX record */
                    if(flash_unlocked()){
                        hex_load();
                    }
                    break; 

                case '\n':  /* ignore LineFeeds */
                    break;

                default:  /* also CR */
                    putchar('\n');
                    break;
            } 
       }                

       MAIN_BLIP = 0;
   } // end while

} // end main




/*
|----------------------------------------------------
|   ERASE_FLASH() - erase application area of FLASH
|----------------------------------------------------
*/
void erase_flash(void)
{  
   char xdata* data xdp;             // pointer to xdata space located 
                                    // in data space
   
    SFRPAGE = ACTIVE_PAGE;           /* Default SFR page (0) */
    EA = 0;                          // disable interrupts

    if(lock_key == 0xAA55){
        FLSCL  = 0x02;    // (all) FLEWT=1= Long Write/Erase Timing, FLRT=0= <=25Mhz SYSCLK

        PSCTL  = 0x03;                   // (0) MOVX erases FLASH
        xdp = APP_BASE;
        while(xdp < APP_END){
            FLKEY = 0xA5;                       /* (all) unlock key #1 */
            FLKEY = 0xF1;                       /* (all) unlock key #2 */
            *xdp = 0;
            xdp += 0x200;   /* next 512 byte page */
        }

        PSCTL = 0x00;                    // (0) MOVX writes target XRAM
    }
    EA =  1;                         // restore interrupt state

}


/*
|----------------------------------------------------
|   HEX_LOAD() - load one HEX record into FLASH
|
|  This routine will load the next HEX data record
|  from the serial data stream into FLASH memory.
|  It is assumed that the starting record character
|  ':' has already be decoded, so the next character
|  in the stream should be the first byte of the
|  record length.
|
|----------------------------------------------------
*/
void hex_load(void)
{

    BYTE code* data cp;                    // pointer used for reading FLASH
    BYTE len;                              // holds the HEX record length field
    BYTE record_type;                      // holds the HEX record type field
    WORD offset;                           // holds the HEX record offset field
                                           // this is the starting address of
                                           // the code image contained in the 
                                           // record
    WORD addr;
    BYTE checksum;                         // holds the HEX record checksum field
    BYTE flash_checksum;                   // holds the checksum calculated after
                                           // the FLASH has been programmed
    BYTE i;                                // temporary int
   
   
     
    // get the record length
    len = hexbyte();
    flash_checksum = len;               // start checksum
      
    // get the starting address (offset field in HEX record)
    offset = hexbyte();
    flash_checksum += offset;
    offset <<= 8;

    i = hexbyte();
    flash_checksum += i;
    offset |= i;

    // get the record type
    record_type = hexbyte();
    flash_checksum += record_type;
    if(record_type == 0x01){   /* End of File record */
        printf("\nDone");
        goto hex_done;
    }

    else if(record_type != 0){
        printf("\n*** Bad Record Type: %02bX", record_type); 
        goto hex_done;
    }      

    else if(offset + len > APP_END+1){
        printf("\n*** Addr Range error: %04bX", offset+len);
        goto hex_done;
    }

  
    // write the record into FLASH
    addr = offset;         // initialize the write pointer
    for( i = 0; i < len; i++){
        flash_write(addr++, hexbyte());
    }
      
    // verify the checksum
    cp = (BYTE code*) offset;           // initialize the read pointer
    checksum = hexbyte();               // get the HEX record checksum field
 
    // add the data field stored in FLASH to the checksum
    for(i = 0; i < len; i++){
        flash_checksum += *cp++;
    } 
      
    // verify the checksum (the flash_checksum should equal zero)
    flash_checksum += checksum;
    if(flash_checksum != 0){
       printf("\n*** Bad Checksum @%04X", offset);
    }

    else{  /* show ADDR */
       printf("\r%04X", offset);
    }

hex_done:
    /* wait for end of line */
    while(_getkey() != '\r'){};
      
}



/*
|------------------------------------------------------------
|   INIT() - system initialization
|
|   This routine is called once immediately after wakeup to
|   initialize the processor and all required routines.
|
|   In general we want to do the minimum initialization here
|   that is needed to get up and running.  The application
|   code will handle the remaining init.
|------------------------------------------------------------
*/
void init(void){
//    int n;

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    // disable watchdog timer
    PCA0MD &= ~0x40;     /* (0) disable watchdog timer */

    // Disable *all* interrupts
    IE = 0x00;          /* (all) EA = 0 */
    IP = 0x00;          /* (all) all low priority */
    EIE1 = 0x00;        /* (all)  disable all extended interrupts */
//    EIP1 = 0x00;        /* (0, F) */
    EIE2 = 0x00;        /* (all) */
//    EIP2 = 0x00;        /* (0, F) */

    //  Select Voltage Regulator
    REG0CN = 0x10;    /* Enable Regulator at 2.6V (high-required for flash prog) */

    //  Enable VDD Monitor
#if !USE_REVB_PCB
    // Note: this F560 chip seems to have a silicon bug in that on reset
    //       the VDD reg is forced back to 2.3V, but if the reset monitor
    //       was set for 2.3V, then it goes into lockup reset.
    //       Even the debugger attaching causes a reset and then latchup.
    // For now, leave threshold to 1.75V and hope there are no brownouts
    //       during FLASH programming.
    //
    VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#else  // F500 chip
    VDM0CN = 0xA0;    /* VDMEN = 1, VDMLVL=1 Vrst-high=2.3V  */
#endif


#if 0  // removed to save space
    P0MAT = 0xFF;     // (0) Match Reg not used
    P0MASK = 0x00;    // (0) No Match pins enabled
    P1MAT = 0xFF;     // (0) Match Reg not used
    P1MASK = 0x00;    // (0) No Match pins enabled
    P2MAT = 0xFF;     // (0) Match Reg not used
    P2MASK = 0x00;    // (0) No Match pins enabled
    P3MAT = 0xFF;     // (0) Match Reg not used
    P3MASK = 0x00;    // (0) No Match pins enabled
#endif

    SFRPAGE = CONFIG_PAGE;        //Port SFR's on Configuration page (0F)

    //  Configure I/O pins
    P0MDIN = 0xFE;    // (F) 0:Analog, 1:digital */
    P0MDOUT = 0x5E;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P0 = 0xFF;        // (all) 1:output high (or input), 0:output low
    P0SKIP = 0x09;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P0.7 [0x80] = 1   0   1  0  CAN_RX = input
                      // P0.6 [0x40] = 1   1   1  0  CAN_TX = output
                      // P0.5 [0x20] = 1   0   1  0  RX0 = input
                      // P0.4 [0x10] = 1   1   1  0  TX0 = output
                      // P0.3 [0x08] = 1   1   1  1  P0_3 = output
                      // P0.2 [0x04] = 1   1   1  0  SCL = output
                      // P0.1 [0x02] = 1   1   1  0  SDA = I/O
                      // P0.0 [0x01] = 0   0   1  1  VREF = analog output




    P1MDIN = 0xFF;    // (F) 0:Analog, 1:digital */
    P1MDOUT = 0x7D;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P1 = 0xFF;        // (all) 1:output high (or input), 0:output low
    P1SKIP = 0xFF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P1.7 [0x80] = 1   0   1  1  BLINK_LED_N (open-drain)
                      // P1.6 [0x40] = 1   1   1  1  STAT_LED_N (Output)
                      // P1.5 [0x20] = 1   1   1  1  N/C
                      // P1.4 [0x10] = 1   1   1  1  MAIN_BLIP (Output)
                      // P1.3 [0x08] = 1   1   1  1  TMR_ISR_BLIP (Output)
                      // P1.2 [0x04] = 1   1   1  1  N/C
                      // P1.1 [0x02] = 1   0   1  1  PB_17_N (input)
                      // P1.0 [0x01] = 1   1   1  1  UART_BLIP (Output)




    P2MDIN = 0x7F;    // (F) 0:Analog, 1:digital */
    P2MDOUT = 0x3F;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P2 = 0xFF;        // (all) 1:output high (or input), 0:output low
    P2SKIP = 0xFF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P2.7 [0x80] = 0   0   1  1  24V_MON (Analog In)
                      // P2.6 [0x40] = 1   0   1  1  LOCAL_SW (input)
                      // P2.5 [0x20] = 1   1   1  1  N/C (output)
                      // P2.4 [0x10] = 1   1   1  1  N/C (output)
                      // P2.3 [0x08] = 1   1   1  1  N/C (output)
                      // P2.2 [0x04] = 1   1   1  1  N/C (output)
                      // P2.1 [0x02] = 1   1   1  1  N/C (output)
                      // P2.0 [0x01] = 1   1   1  1  N/C (output)

#if USE_REVB_PCB
    P4MDOUT = 0xF0;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P4 = 0x0F;        // 1:output high (or input), 0:output low
                      //              out hl
                      // P4.7 [0x80] = 1   0   P4_7 spare
                      // P4.6 [0x40] = 1   0   P4_6 spare
                      // P4.5 [0x20] = 1   0   P4_5 spare
                      // P4.4 [0x10] = 1   0   P4_4 spare
                      // P4.3 [0x08] = 0   1   DIPSW4 Input
                      // P4.2 [0x04] = 0   1   DIPSW3 Input
                      // P4.1 [0x02] = 0   1   DIPSW2 Input
                      // P4.0 [0x01] = 0   1   DIPSW1 Input
#endif

    /*
    |      XBR0.7 = CP1AE, 0=disable Async CP1
    |      XBR0.6 = CP1E, 0=disable CP1
    |      XBR0.5 = CP0AE, 0=disable Async CP0
    |      XBR0.4 = CP0E, 0=Disable CP0
    |      XBR0.3 = SMB0E, 0=Disable SMB
    |      XBR0.2 = SPIOE, 0=Enable SPI
    |      XBR0.1 = CAN0E, 1=Enable CAN
    |      XBR0.0 = URT0E, 1=Enable UART0
    */
    XBR0 = 0x03;     /* (F)  */

    /*
    |      XBR1.7 = T1E, 0=disable T1
    |      XBR1.6 = T0E, 0=disable T0
    |      XBR1.5 = ECIE, 0 =disable PCA0 External counter input
    |      XBR1.4 = PCA0ME.2, 0    000=CEX0, CEX1, CEX2, CEX3, CEX4 disabled
    |      XBR1.3 = PCA0ME.1, 0
    |      XBR1.2 = PCA0ME.0, 0
    |      XBR1.1 = SYSCKE, 0=disable SYSCLK output
    |      XBR1.0 = reserved, 0
    */
    XBR1 = 0x00;     /* (F)  */

    /*
    |      XBR2.7 = WEAKPUD, 0=enable weak pullups
    |      XBR2.6 = XBARE, 1=Enable Crossbar
    |      XBR2.5 = reserved, 0
    |      XBR2.4 = reserved, 0
    |      XBR2.3 = reserved, 0
    |      XBR2.2 = reserved, 0
    |      XBR2.1 = reserved, 0
    |      XBR2.0 = LIN0E, 0 = disable LIN
    */
    XBR2 = 0x40;     /* (F) enable: crossbar, weak pullups  */

    BLINK_LED_N = 0;    // Blink LAMP ON
    BLINK_LED_N = 1;    // Blink LAMP ON
    BLINK_LED_N = 0;    // Blink LAMP ON
    BLINK_LED_N = 1;    // Blink LAMP ON




    /*
     |  Setup for internal oscillator for:
     |
     |   Up till now we have been running on internal 24.0Mhz/128 oscillator.
     |   We'll switch to full 24.0mhz mode
     */
    CLKSEL = 0x00;     // (F) stay with internal oscillator
    OSCICN = 0xC7;     // (F) Use Internal Osc / 1  (24.0mhz)
    OSCXCN = 0x00;     // (F) External OSC disabled
    CLKMUL = 0x00;     // (F) Clock multiplier disabled

    /*
     |  Setup Time Based Interrupt using Timer0:
     |    Timer 0 in 16-bit mode 1, runs on clk=sysclk/4
     |    Must overflow every 1.0msec =>  counts 1.0msec*sysclk/4 times
     |
     |    reload = 65536-[(24.0E6/4)*10e-3] = 65536-60000 = 5536
     */
    CKCON = 0x09; // (all) Timer1.clk=sysclk, timer0.clk=prescaled_clk=sysclk/4

    TMOD = 0x21;  // (all) Timer1=8-bit autoreload (mode2)
                  // Timer0=16-bit timer (mode1)
    TL0 = TH0 = 0xFF;  // (all) immediate reload
    TR0 = 1;      // TCON.4 (all) start timer 0
    ET0 = 1;      // IE.1 (all) Enable Timer 0 Interrupt

#if USE_REVB_PCB
    dipsw = (~P4) & 0x0F;  // (all) - used by uart_init()
#else
    dipsw = 0x01;   // 115200 baud
#endif

    uart_init();       /* setup UART0 and Timer1 for communcations */

    TB80 = 1;        /* UART0 & TIMER0 IRQ's sent to BOOT ISR's */

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    REF0CN = 0x07;   /* (0) use internal VREF=1.5V, enable Temp sensor */

    RSTSRC = 0x02;   /* (0) Enable VDD monitor RESET source */

    EA = 1;   // run interrupts
}

/*
|-------------------------------------------------------------------------
|  TIMER0_ISR()  -  Timer 0 interrupt service routine
|
|  This routine is called every 10msec as a result of Timer0 overflow.
|-------------------------------------------------------------------------
*/
void Timer0_ISR (void) interrupt 1
{
    TMR_ISR_BLIP = 1;
    TR0 = 0;    /* stop timer 0 */
    TH0 = HIGHBYTE(5536);  /* (all) 10msec */
    TL0 = LOWBYTE(5536);
    TR0 = 1;   /* start timer 0 */

    timer++;   /* global tick timer */

    task_flg = 1;  /* time to execute next "task" in main loop */
    TMR_ISR_BLIP = 0;
}

/*
|---------------------------------------
|   DELAY() -  delay 10msec x N 
|---------------------------------------
*/
#if 0
void delay(int dly)  
{
    int stime;
    
    stime = timer;
    while(timer - stime < dly){ }; 
}
#endif

/*
|-------------------------------------------------------------------
|   VERIFY_APP_CKSUM() -  compute checksum of application code bank
|
|   Checksum is summation of all bytes from APP_BASE to APP_END,
|   not including the checksum bytes at APP_END-1, APP_END.
|
|-------------------------------------------------------------------
*/
BYTE verify_app_cksum(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    WORD cksum;
    BYTE  ck_l;
    BYTE  ck_h;
   
    cp = APP_BASE;    
    cksum = 0;
    while(cp < APP_END-1){
        cksum += *cp;
        cp++;
    }
    ck_l = *cp++;
    ck_h = *cp;

    // check results
    return(chkchk(cksum, ck_l, ck_h));
}

/*
|-------------------------------------------------------------------
|   SET_APP_CKSUM() -  compute and store checksum bytes
|
|   This routine will compute and write the checksum bytes
|   to the last two locations of APP code space.  It assumes
|   that these bytes have not already been written.
|-------------------------------------------------------------------
*/
void set_app_cksum(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    WORD cksum;
   
    cp = APP_BASE;    
    cksum = 0;
    while(cp < APP_END-1){
        cksum += *cp;
        cp++;
    }

    // write 2 checksum bytes
    flash_write(APP_END-1, cksum & 0xFF);
    flash_write(APP_END, cksum>>8);

    printf("\nStored APP cksum: %04Xh", cksum);

}



/*
|-------------------------------------------------------------------
|   CHK_APP()  -  check for erased FLASH
|-------------------------------------------------------------------
*/
BYTE chk_app(void)
{
    BYTE code* cp;              // pointer used for reading FLASH

    cp = APP_BASE;
    if( (*cp++ != 0xFF) || (*cp++ != 0xFF) || (*cp != 0xFF) )
        return(1);  /* code found */
    else
        return(0);  /* No code found */
}


/*
|-------------------------------------------------------------------
|   RUN_APP() - launch application code
|-------------------------------------------------------------------
*/
void run_app(void)
{
    void (*app)();                // function pointer declaration


#if !USE_REVB_PCB
    VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#endif
    printf("\nLaunching App @%04X...", APP_BASE);
    while(tx_busy){};  /* wait for message to send. */
    IE = 0x00;         /* EA = 0, UART0=off, TIMER0=off */
    lock_key = 0;      /* lock */
    TB80 = 0;          /* IRQ's redirected to APP */
    app = APP_BASE;    /* Where to jump..  */
    app();             /* see ya!!! */
}


/*
|-------------------------------------------------------------------------
|   SHOW_VERS()  - print program version string on debug port
|--------------------------------------------------------------------------
*/
void show_vers(void)
{
    /* Show version string in format of
     |   "Version Name, 1.23 3/15/02 - Mar 15 08:19:50 2002"
     |   where Version Name and version #'s are defined
     |   in project.h file.
     */
    printf("\n\n%s, V%bd.%02bd - %bd/%02bd/%02bd", 
        Version_Name, 
        LOWBYTE(*bootVersion),   // Major
        HIGHBYTE(*bootVersion),  // Minor
        Version_Month,
        Version_Day,
        Version_Year);
    printf(" (%s %s)", 
        __TIME__,
        __DATE__);
}


/*
|-------------------------------------------------------------------
|   HEXBYTE() - return next HEX BYTE value from character stream 
|-------------------------------------------------------------------
*/
BYTE hexbyte(void)
{
    BYTE val;

    val = (hexnib() << 4) + hexnib();
    return(val);
}

/*
|-------------------------------------------------------------------
|   HEXNIB() - return next HEX NIBBLE value from character stream 
|-------------------------------------------------------------------
*/
BYTE hexnib(void)
{
    BYTE val;

    val = _getkey();
    val = val - '0';
    if(val > 9)
       val -= 7;
    return(val);
}


/*
|-------------------------------------------------------------------
|   FLASH_WRITE()  - write BYTE to FLASH memory
|-------------------------------------------------------------------
*/
void flash_write(WORD addr, BYTE val)
{
    BYTE xdata* data xdp;                  // pointer used for writing FLASH

//    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    /* ignore any writes outside APP area */
    if((addr < APP_BASE) || (addr > APP_END))
        return;
    xdp = (BYTE xdata*) addr;         // initialize the write pointer

    EA = 0;                             // disable interrupts (precautionary)   

    if(lock_key == 0xAA55){
        FLSCL  = 0x02;    // (all) FLEWT=1= Long Write/Erase Timing, FLRT=0= <=25Mhz SYSCLK

        PSCTL  = 0x01;                      // (0) MOVX writes FLASH
   
        FLKEY = 0xA5;                       /* (all) unlock key #1 */
        FLKEY = 0xF1;                       /* (all) unlock key #2 */
        // write the record into FLASH
        *xdp = val;
      
        PSCTL = 0x00;                       // (0) MOVX writes target XRAM
    }
    EA = 1;                             // restore interrupts to previous state
}

/*
|-------------------------------------------------------------------
|   VERIFY_BOOT_CKSUM() -  compute checksum of BOOT code bank
|
|   Checksum is summation of all bytes from APP_BASE to APP_END,
|   not including the checksum bytes at APP_END-1, APP_END.
|
|-------------------------------------------------------------------
*/
BYTE verify_boot_cksum(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    WORD cksum;
    BYTE  ck_l;
    BYTE  ck_h;

    cp = BOOT_BASE;
    cksum = 0;
    while(cp < BOOT_END-1){
        cksum += *cp;
        cp++;
    }
    ck_l = *cp++;
    ck_h = *cp;

    printf("\nBoot ");
    // Check results
    return(chkchk(cksum, ck_l, ck_h));

}

// Check checksum Results
BYTE chkchk(WORD cksum, BYTE ck_l, BYTE ck_h)
{
    printf(" Cksum: %04Xh  ", cksum);

    if( ((cksum & 0xFF)==ck_l) && ((cksum >> 8) == ck_h)) { /* checksum matches */
        printf("OK");
        return(1);
    }
    else if( (ck_l == 0x34) && (ck_h == 0x12) ) {   /* 0x1234 means bypass check */
        printf("BYP:1234h");
        return(1);
    }
    else{
        printf("BAD should be: %02bX%02bXh", ck_h, ck_l);
        return(0);
    }
}


/*
|-------------------------------------------------------------------
|   SET_BOOT_CKSUM() -  compute and store BOOT checksum bytes
|
|   This routine will compute and write the checksum bytes
|   to the last two locations of BOOT code space.  It assumes
|   that these bytes have not already been written.
|-------------------------------------------------------------------
*/
void set_boot_cksum(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    WORD cksum;
    BYTE xdata* data xdp;                  // pointer used for writing FLASH

    cp = BOOT_BASE;
    cksum = 0;
    while(cp < BOOT_END-1){
        cksum += *cp;
        cp++;
    }

    // write 2 checksum bytes
    // (Note cannot use FLASH_WRITE() because its outside APP area )

//    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    EA = 0;                     // disable interrupts (precautionary)
    FLSCL  = 0x02;              // (all) FLEWT=1= Long Write/Erase Timing, FLRT=0= <=25Mhz SYSCLK
    if(lock_key == 0xAA55){
    
        xdp = (BYTE xdata*) BOOT_END-1;     // initialize the write pointer
        PSCTL  = 0x01;                      // (0) MOVX writes FLASH
        FLKEY = 0xA5;                       /* (all) unlock key #1 */
        FLKEY = 0xF1;                       /* (all) unlock key #2 */

        *xdp = cksum & 0xFF;

        xdp = (BYTE xdata*) BOOT_END;       // initialize the write pointer
        FLKEY = 0xA5;                       /* (all) unlock key #1 */
        FLKEY = 0xF1;                       /* (all) unlock key #2 */
        *xdp = cksum >> 8;

        PSCTL = 0x00;                       // (0) MOVX writes target XRAM
    }
    EA = 1;                             // restore interrupts to previous state

    printf("\nStored BOOT cksum: %04Xh", cksum);

}


/*
|-------------------------------------------------------------------
|    FLASH_UNLOCKED()  -  check if flash is currently unlocked
|-------------------------------------------------------------------
*/
BYTE flash_unlocked(void)
{

    if(lock_key == 0xAA55){
        return(1);
    }
    else{
        printf("\nFLASH locked!\n");
        return(0);
    }
}


/* end BOOT.C */