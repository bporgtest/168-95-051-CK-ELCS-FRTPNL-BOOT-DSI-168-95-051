/*
|=============================================================
|   BOOT.H   -   Defines for BOOT
|
|=============================================================
*/

#define TRUE         1
#define FALSE        0

/*  Version numbers follow form of:  x.yy 
 |      x = major version:  0..9
 |      y = minor version: 00..99
 */
#define Version_Name   "FP_BOOT"
#define Version_Year    10    /* base year 2000 */
#define Version_Month    9    /* Sep */
#define Version_Day     15

#define USE_REVB_PCB      1    // 0=REVA, 1=REVB

// Boot version storage area
#define bootVersion ((int code *) 0xFFC)


// *** Common Defines **
#if !defined(BYTE_DEF)
  typedef unsigned char BYTE;
  typedef unsigned int WORD;
  typedef unsigned long;
  #define BYTE_DEF
#endif  

#if !defined(min)
  #define MAX(a,b) (((a) > (b)) ? (a) : (b))
  #define MIN(a,b) (((a) < (b)) ? (a) : (b))
  #define RANGE_LMT(a, l, h) (((a) > (h)) ? (h) : (((a) < (l)) ? (l) : (a)))
#endif


#if !defined(LOWBYTE)
  #define LOWBYTE(word)   ((BYTE)( (word)&0xFF) )
  #define HIGHBYTE(word)  (LOWBYTE( (word)>>8 ) )
  #define DIM(x)          (sizeof(x) / sizeof(x[0]))
#endif

//-----------------------------------------------------------------------------
// Global CONSTANTS
//-----------------------------------------------------------------------------

#define BOOT_BASE    0x0000            // Start of BOOT code area
#define BOOT_END     0x0FFF            // End of BOOT code area
#define APP_BASE     0x1000            // Start of Application code
#define APP_END      0x77FF            // End of Application code
#define CHKSUM_L     (APP_END-1)       // Location of LOW checksum byte
#define CHKSUM_H     (APP_END)         // Locationof HIGH checksum byte

//
//  Flash Memory Map (C8051F561):
//       0x7C00-7FFF reserved for SiLabs
//       0x7A00-7BFF reserved for flash lock byte
//       0x7800-79FF NV application Data storage
//       0x1000-77FF Application Code
//       0x0000-0FFF Boot Loader
//


//  *** Global Values ***
//  These values are owned by TM.C module and
//  are "extern" to other modules.
//
#if defined(BOOT_C)
  #define  _EXTRN_            // inside BOOT.C module
#else
  #define  _EXTRN_  extern    // all other modules
#endif


#define  TB80    TBX0        // use more common name for SCON0.3

/*** add global values here ***/
_EXTRN_ BYTE xdata  dipsw;


/*  Port Usage   */
sbit   VREF         = P0^0;   /* P0.0 VREF (analog) */
sbit   SDA          = P0^1;   /* P0.1 I2C Data */
sbit   SCL          = P0^2;   /* P0.2 I2C Clk */
sbit   P0_3         = P0^3;   /* P0.3 N/C */
sbit   TX0          = P0^4;   /* P0.4 UART0 TX Debug output */
sbit   RX0          = P0^5;   /* P0.5 UART0 RX Debug input */
sbit   CAN_TX       = P0^6;   /* P0.6 CAN Comm */
sbit   CAN_RX       = P0^7;   /* P0.7 CAN Comm */

sbit   P1_0         = P1^0;   /* P1.0 Blip TP8 */
  #define  UART_BLIP    P1_0       /* Test blip each UART ISR */
sbit   PB_17_N      = P1^1;   /* P1.1 CH_17 Pushbutton (0=Pushed) */
sbit   P1_2         = P1^2;   /* P1.2 N/C */
sbit   P1_3         = P1^3;   /* P1.3 Blip TP9 */
  #define  TMR_ISR_BLIP   P1_3     /* blip each 1.0msec timer isr */
sbit   P1_4         = P1^4;   /* P1.4 Blip TP10 */
  #define  MAIN_BLIP    P1_4      /* test Blip each main loop */
sbit   P1_5         = P1^5;   /* P1.5 N/C */
sbit   LED1_N       = P1^6;   /* P1.6 BLINK LED (0=on) */
  #define  BLINK_LED_N  LED1_N
sbit   LED2_N       = P1^7;   /* P1.7 STAT LED (0=on) */
  #define  STAT_LED_N   LED2_N

sbit   MON_24V      = P2^0;   /* P2.0 24V Supply monitor (Analog In) */
sbit   LOCAL_SW     = P2^1;   /* P2.1 Local/Remote Switch (0=Local, 1=Remote) */
sbit   P2_2         = P2^2;   /* P2.2 N/C */
sbit   P2_3         = P2^3;   /* P2.3 N/C */
sbit   P2_4         = P2^4;   /* P2.4 N/C */
sbit   P2_5         = P2^5;   /* P2.5 N/C */
sbit   P2_6         = P2^6;   /* P2.6 N/C */
sbit   P2_7         = P2^7;   /* P2.7 N/C */

sbit   C2D          = P3^0;   /* P3.0 C2D Programming Pin */

// Note: P4 ports are not bit addressible
#define  DIPSW1       0x01    /* P4.0 DIPSW #1 Input, 0=On, 1=Off */
#define  DIPSW2       0x02    /* P4.1 DIPSW #2 Input, 0=On, 1=Off */
#define  DIPSW3       0x04    /* P4.2 DIPSW #3 Input, 0=On, 1=Off */
#define  DIPSW4       0x08    /* P4.3 DIPSW #4 Input, 0=On, 1=Off */
//     P4_4           0x10    /* P4.4 (spare) */
//     P4_5           0x20    /* P4.5 (spare) */
//     P4_6           0x40    /* P4.6 (spare) */
//     P4_7           0x80    /* P4.7 (spare) */


#undef _EXTRN_       

/*** Function prototypes ***/
void main (void);
BYTE hex2char();
void init(void);
void delay(int dly);
BYTE verify_app_cksum(void);
BYTE chk_app(void);
void run_app(void);
void erase_flash(void);
void show_vers(void);
BYTE hexbyte(void);
BYTE hexnib(void);
void hex_load(void);
void set_app_cksum(void);
void flash_write(WORD addr, BYTE val);
BYTE verify_boot_cksum(void);
void set_boot_cksum(void);
BYTE flash_unlocked(void);
BYTE chkchk(WORD cksum, BYTE ck_l, BYTE ck_h);


/* end BOOT.H */
