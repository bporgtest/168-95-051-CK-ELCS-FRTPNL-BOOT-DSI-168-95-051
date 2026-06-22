/*  UART.C  -  4/02/03
|=========================================================================
|
|  UART.C  - Uart routines for Table Module BOOT routine
| 
|  Routines to handle Serial Port UART task using Cygnal 8051C040 UART0.
| 
|  Routines in this module:
|   INIT_UART()  -  initialize serial debug channel
|   if_getchar()  - return serial character (if available)
|   if_getkey()  - check if character is ready without ECHO
|   _getkey() - low level get character (no echo)
|   gets() - input string
|   clear_screen()  -  clear debug terminal screen
|   PUTCHAR() - send char to terminal
| 
|  These routines are setup to work in conjunction with the
|  Keil library routines:
|    getchar()
|    printf()
|    scanf() 
|    etc...
|
|  Notes:
|    1)  CAUTION!!! - these routines set the SFRPAGE register to 0
|        to access the serial registers.   Calling routines must remember
|        to restore SFRPAGE values as needed between printouts.
|
|
|  Created:  4/28/03  S. Taylor
|  Updated:  4/29/03  S. Taylor
|========================================================================= 
*/

#include "compiler_defs.h"    // Compiler macros
#include "C8051F560_defs.h"   // Register Defines
#include <ctype.h>       // isprint()
#include "boot.h"

#define UART_C
#include "uart.h"     // global defines
#undef  UART_C

/*** local prototypes ***/
#if USE_IRQ
void low_putc(char c);
#endif

/*
|-------------------------------------------------------------------------
|   INIT_UART()  -  initialize serial debug channel
|--------------------------------------------------------------------------
*/
void uart_init(void)
{

    /* Setup UART0
     |  Format:  8N1
     |  Use dedicated Baud Rate Generator:
     |  for: 19200 baud
     |     Reload = 65536-(sysclk/2*baud)=65536-(24.0E6/2/19200)=65536-625=64911
     |  for: 115200 baud
     |     Reload = 65536-(sysclk/2*baud)=65536-(24.0E6/2/115200)=65536-104.16=65432
     |
     */
    #define BAUD_19200   64911 
    #define BAUD_115200  65432

    SFRPAGE = CONFIG_PAGE;        //Port SFR's on Configuration page (0F)
    if(dipsw & DIPSW1){  // 115200
        SBRLH0 = HIGHBYTE(BAUD_115200);  // (0F)
        SBRLL0 = LOWBYTE(BAUD_115200);
    }
    else {   // 19200
        SBRLH0 = HIGHBYTE(BAUD_19200);  // (0F)
        SBRLL0 = LOWBYTE(BAUD_19200);
    }
    SBCON0 = 0x43;   // (0F) Enable, prescale = 1

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */
    SMOD0 = 0x0C;    // (0) 8 bits, no parity
    SCON0 = 0x10;    // (0) RX Enable

#if USE_IRQ
    TI0 = 0;         // ready to send
    RI0 = 0;         // none received 
    PS = 1;          // high priority
    tx_in = 0;       // FIFO head pointer
    tx_out = 0;      // FIFO tail pointer (empty)
    tx_busy = 0;   
    rx_in = 0;       // FIFO head pointer
    rx_out = 0;      // FIFO tail pointer (empty)
    ES0 = 1;         // enable UART0 interrupts (RX & TX)
#else  // use polled mode
    TI0 = 1;         // start with TX Ready 
    RI0 = 0;         // none received 
    ES0 = 0;         // disable UART0 interrupts
#endif

}




/*
|--------------------------------------------------------------
|  _getkey() - low level get character (no echo)
|
|  return next character - wait if needed
|--------------------------------------------------------------
*/
char _getkey (void)
{
    char c;

#if USE_IRQ   // interrupt version
    while(rx_in == rx_out){};  /* wait for character ready */
    c = rx_buf[rx_out];
    rx_out = (rx_out + 1) & (RX_BUF_LEN-1);
#else   // polled mode 
    SFRPAGE = ACTIVE_PAGE;   /* page 0 */
    while(!RI0){};  /* wait for character ready */
    c = SBUF0;
    RI0 = 0;
#endif
    return(c);
}


/*
|--------------------------------------------------------------
|  if_getchar()  - return serial character (if available)
|
|  return next character if available, otherwise
|  return NULL (0);
|--------------------------------------------------------------
*/
#if 0   /* not currently used */
char if_getchar(void)
{
    char c;

#if USE_IRQ
    if(rx_in != rx_out)
        c = getchar();   /* with echo */
    else
        c = 0;  /* none ready */
#else  // polled mode
    SFRPAGE = ACTIVE_PAGE;   /* page 0 */
    if(RI0){
        c = getchar();
    }
    else{
        c = 0;
    }
#endif
    return(c);
}
#endif

/*
|--------------------------------------------------------------
|  if_getkey()  - check if character is ready without ECHO
|
|  return next character if available, otherwise
|  return NULL (0);
|--------------------------------------------------------------
*/
char if_getkey(void)
{
    char c;

#if USE_IRQ
    if(rx_in != rx_out)
        c = _getkey();   /* no echo */
    else
        c = 0;  /* none ready */
#else  // polled mode
    SFRPAGE = ACTIVE_PAGE;   /* page 0 */
    if(RI0){
        c = _getlkey();
    }
    else{
        c = 0;
    }
#endif
    return(c);
}


/*
|--------------------------------------------------------------
|  gets() - input string
|
|  This routine replaces the standard library version of gets().
|  This version will abort on any <ESC> or <Cntrl-C> key and 
|  will leave an <ESC> character in the first string position.
|  Otherwise it works the same as the normal gets().
|
|  Note:  this routine includes MXLEN parameter to match the
|         verion in the Keil library, even though this isn't
|         standard ANSI.
|--------------------------------------------------------------
*/
#if 0  // not currently used
char *gets(char *s, int mxlen)
{
    char c;
    char *ps;
    
    ps = s;   /* mark beginning of string */
    while(1){
        c = _getkey();  /* no echo */
#if 1
        if(c == '\r'){
            putchar('\n');   /* also echo's '\r' */
            break;
        }
#else
        if(c == '\n'){
            putchar(c);
            break;
        }
#endif
        else if(c == ESC){  /* abort on <ESC> */
            s = ps;  /* dump any char's so far */
            *s++ = ESC;  
            break;
        }
        else if(c == CNTL_C){
            s = ps;
            *s++ = ESC;  
            break;
        }
        else if(c == '\b'){  /* BKSP */
            if(s > ps){  /* any char in string? */
                putchar('\b');
                putchar(' ');
                putchar('\b');
                s--;
            }
            else{   /* return with just <BKSP> in buffer */
                s = ps;
                *s++ = c;
                break;
            }
        }
        else if((s-ps) >= mxlen) {   /* stop when full */
            break;
        }
        else{
            *s++ = c;
            putchar(c);  /* echo */
        }
    }
    *s = '\0';
    if((c == ESC)||(c == CNTL_C))
        return(0);
    else
        return(s);
}
#endif


/*
|-------------------------------------------------------------------------
|   clear_screen()  -  clear debug terminal screen
|--------------------------------------------------------------------------
*/
#if 0  // not currently used
void clear_screen(void)
{

#if 0
    if((BYTE)config[CFG_DB_TERM_TYPE] == 1){    /* VT52 terminal (Hyperterminal) */
        putchar(ESC); 
        putchar('H');  /* home */
        putchar(ESC);
        putchar('J');  /* clr screen */
    }
    else{    /* TV910/920 terminal (XTALK) */
        putchar(26);   /* ^Z = home & clr screen */
    }
#else  /* Hardcoded terminal type */

    // TV910/920  terminal (XTALK) 
    //  putchar(26);   /* ^Z = home & clr screen */

    // VT52 terminal (Hyperterminal) 
    putchar(ESC); 
    putchar('H');  /* home */
    putchar(ESC);
    putchar('J');  /* clr screen */
#endif
}
#endif


/*
|-------------------------------------------------------------------------
|  PUTCHAR() - send char to terminal
|     expands '\n' into CR LF
|--------------------------------------------------------------------------
*/
char putchar (char c)  {

#if USE_IRQ  //  Interrupt version 
    if (c == '\n') 
        low_putc('\r');
    low_putc(c);
    return (c);

#else  // use simple polled mode
    SFRPAGE = ACTIVE_PAGE;   /* page 0 */
    if (c == '\n')  {
        while (!TI0);
        TI0 = 0;
        SBUF0 = '\r';                /* output CR  */
    }
    while (!TI0);
    TI0 = 0;
    return (SBUF0 = c);

#endif
}


#if USE_IRQ
/*
|--------------------------------------------------------------------
|   LOW_PUTC()  -  low level PUTC for IRQ mode
|--------------------------------------------------------------------
*/
void low_putc(char c)
{

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */
    if(tx_busy){ 
        // if buffer is full then wait for room 
        while((tx_in+1 & (TX_BUF_LEN-1)) == tx_out){}; 

        // push into FIFO
        tx_buf[tx_in] = c;
        tx_in = (tx_in+1) & (TX_BUF_LEN-1);
    }
    else{ 
        /* if empty then send directly (will get interrupt when done) */
        tx_busy = 1;
        SBUF0 = c;
    }
}

/*
|--------------------------------------------------------------------
|   SIO0_ISR()  -   UART0 interrupt service routine
|
|   This routine is executed either at the completion of
|   a TX operation or when a new character is received.
|
|   For TX interrupts, send next character from FIFO, if available.
|   For RX interrupts, grab character and store in FIFO.
|
|--------------------------------------------------------------------
*/
void sio0_isr(void) interrupt 4   /* vector at 0x0023 */
{
    int  temp;

    UART_BLIP = 1;

    // SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    if(TI0){  /* previous TX complete - now ready for next char? */
        TI0 = 0;
        if(tx_in != tx_out){  /* not empty */
            SBUF0 = tx_buf[tx_out];
            tx_out = (tx_out + 1) & (TX_BUF_LEN-1);
            tx_busy = 1;
        }
        else{  /* nothing more to send */
            tx_busy = 0;
        }
    } 

    if(RI0) {
        RI0 = 0;

        // push into FIFO
        rx_buf[rx_in] = SBUF0;

        // Advance buffer (unless already full) 
        temp = (rx_in+1) & (RX_BUF_LEN-1);
        if(temp != rx_out)  /* equal means full */
            rx_in = temp;
    }    

    UART_BLIP = 0;

}

#endif

/* end uart.c */
