$NOMOD51
;
; CST_BOOT.A51  -  Startup Code for Boot.C
;
;
APPBASE    EQU   1000H     ;Application base address

;------------------------------------------------------------------------------
;  This file is part of the C51 Compiler package
;  Copyright (c) 1988-2002 Keil Elektronik GmbH and Keil Software, Inc.
;------------------------------------------------------------------------------
;  STARTUP.A51:  This code is executed after processor reset.
;
;  To translate this file use A51 with the following invocation:
;
;     A51 STARTUP.A51
;
;  To link the modified STARTUP.OBJ file to your application use the following
;  BL51 invocation:
;
;     BL51 <your object file list>, STARTUP.OBJ <controls>
;
;------------------------------------------------------------------------------
;
;  User-defined Power-On Initialization of Memory
;
;  With the following EQU statements the initialization of memory
;  at processor reset can be defined:
;
;               ; the absolute start-address of IDATA memory is always 0
IDATALEN        EQU    100H     ; the length of IDATA memory in bytes.
;
XDATASTART      EQU     0H      ; the absolute start-address of XDATA memory
XDATALEN        EQU  07FFH      ; the length of XDATA memory in bytes.
; ** Note: only clear first 2K XRAM to save boot time **
;
PDATASTART      EQU     0H      ; the absolute start-address of PDATA memory
PDATALEN        EQU     0H      ; the length of PDATA memory in bytes.
;
;  Notes:  The IDATA space overlaps physically the DATA and BIT areas of the
;          8051 CPU. At minimum the memory space occupied from the C51
;          run-time routines must be set to zero.
;------------------------------------------------------------------------------
;
;  Reentrant Stack Initilization
;
;  The following EQU statements define the stack pointer for reentrant
;  functions and initialized it:
;
;  Stack Space for reentrant functions in the SMALL model.
IBPSTACK        EQU     0       ; set to 1 if small reentrant is used.
IBPSTACKTOP     EQU     0FFH+1  ; set top of stack to highest location+1.
;
;  Stack Space for reentrant functions in the LARGE model.
XBPSTACK        EQU     0       ; set to 1 if large reentrant is used.
XBPSTACKTOP     EQU     0FFFFH+1; set top of stack to highest location+1.
;
;  Stack Space for reentrant functions in the COMPACT model.
PBPSTACK        EQU     0       ; set to 1 if compact reentrant is used.
PBPSTACKTOP     EQU     0FFFFH+1; set top of stack to highest location+1.
;
;------------------------------------------------------------------------------
;
;  Page Definition for Using the Compact Model with 64 KByte xdata RAM
;
;  The following EQU statements define the xdata page used for pdata
;  variables. The EQU PPAGE must conform with the PPAGE control used
;  in the linker invocation.
;
PPAGEENABLE     EQU     0       ; set to 1 if pdata object are used.
;
PPAGE           EQU     0       ; define PPAGE number.
;
PPAGE_SFR       DATA    0A0H    ; SFR that supplies uppermost address byte
;               (most 8051 variants use P2 as uppermost address byte)
;
;------------------------------------------------------------------------------

; Standard SFR Symbols
ACC     DATA    0E0H
B       DATA    0F0H
SP      DATA    81H
DPL     DATA    82H
DPH     DATA    83H
EA      BIT     0A8H.7    ;Global Interrupt Enable
TB80    BIT     98H.3     ;TB80 bit in SCON0 - used to direct UART0 interrupt
                          ;  (see below)
PCA0MD  DATA    0D9H      ;WDOG control

                NAME    ?C_STARTUP


?C_C51STARTUP   SEGMENT   CODE
?STACK          SEGMENT   IDATA

                RSEG    ?STACK
                DS      1

                EXTRN CODE (?C_START)
                EXTRN CODE (SIO0_ISR)
                EXTRN CODE (Timer0_ISR)
                PUBLIC  ?C_STARTUP

                CSEG    AT      0

?C_STARTUP:     LJMP    STARTUP1

;
;  Here we pass thru all interrupt vectors to application code
;  at 0x1000.   Don' forget to tell compiler to NOT create vectors
;   (NOIV).
;
                CSEG    AT      0003h     ;int 0 - External Interrupt 0 (/INT0)
                LJMP    APPBASE+03h

;
;  TIMER0 is used by both BOOT code and APP code.
;  Use TB80 bit in SCON0 to decide branch.
;
                CSEG    AT      000Bh     ;int 1 - Timer 0 overflow
                JB      TB80, tb1
                LJMP    APPBASE+0Bh

                CSEG    AT      0013h     ;int 2 - External Interrupt 1 (/INT1)
                LJMP    APPBASE+13h
;  LJMP here where is fits...
tb1:            LJMP    Timer0_ISR        ;Boot code Timer ISR

                CSEG    AT      001Bh     ;int 3 - Timer 1 overflow
                LJMP    APPBASE+1Bh

;
;  UART0 is used by both BOOT code and APP code.
;  Use TB80 bit in SCON0 to decide branch.
;
                CSEG    AT      0023h     ;int 4 - UART0
                JB      TB80, ub1
                LJMP    APPBASE+23h       ;App code handler

                CSEG    AT      002Bh     ;int 5 - Timer 2
                LJMP    APPBASE+2Bh
ub1:            LJMP    SIO0_ISR           ;Boot code UART0 ISR

                CSEG    AT      0033h     ;int 6 - SPI
                LJMP    APPBASE+33h

                CSEG    AT      003Bh     ;int 7 - SMB
                LJMP    APPBASE+3Bh

                CSEG    AT      0043h     ;int 8 - ADC0 Window Comparator
                LJMP    APPBASE+43h

                CSEG    AT      004Bh     ;int 9 - ADC0 End of Conversion
                LJMP    APPBASE+4Bh

                CSEG    AT      0053h     ;int 10 - PCA0
                LJMP    APPBASE+53h

                CSEG    AT      005Bh     ;int 11 - Comparator 0
                LJMP    APPBASE+5Bh

                CSEG    AT      0063h     ;int 12 - Comparator 1
                LJMP    APPBASE+63h

                CSEG    AT      006Bh     ;int 13 - Timer 3
                LJMP    APPBASE+6Bh

                CSEG    AT      0073h     ;int 14 - LIN0
                LJMP    APPBASE+73h

                CSEG    AT      007Bh     ;int 15 - VREG Dropout
                LJMP    APPBASE+7Bh

                CSEG    AT      0083h     ;int 16 - CAN0
                LJMP    APPBASE+83h

                CSEG    AT      008Bh     ;int 17 - Port Match
                LJMP    APPBASE+8Bh

                CSEG    AT      0093h     ;int 18 - UART1
                LJMP    APPBASE+93h

                CSEG    AT      009Bh     ;int 19 - PCA1
                LJMP    APPBASE+9Bh

                CSEG    AT      00A3h     ;int 20 - Comparator 2
                LJMP    APPBASE+0A3h

                CSEG    AT      00ABh     ;int 21 - Timer 4
                LJMP    APPBASE+0ABh

                CSEG    AT      00B3h     ;int 22 - Timer 5
                LJMP    APPBASE+0B3h

                CSEG    AT      00BBh     ;int 23 - Re-enter BOOT monitor
                SETB    TB80              ;force BOOT monitor wakeup
                LJMP    STARTUP2
;
;
;
                RSEG    ?C_C51STARTUP
STARTUP1:       CLR     TB80           ;normal wakeup

STARTUP2:       CLR     EA             ;make sure interrupts are OFF
                MOV     PCA0MD,#00     ;disable WDOG

IF IDATALEN <> 0
                MOV     R0,#IDATALEN - 1
                CLR     A
IDATALOOP:      MOV     @R0,A
                DJNZ    R0,IDATALOOP
ENDIF

IF XDATALEN <> 0
                MOV     DPTR,#XDATASTART
                MOV     R7,#LOW (XDATALEN)
  IF (LOW (XDATALEN)) <> 0
                MOV     R6,#(HIGH (XDATALEN)) +1
  ELSE
                MOV     R6,#HIGH (XDATALEN)
  ENDIF
                CLR     A
XDATALOOP:      MOVX    @DPTR,A
                INC     DPTR
                DJNZ    R7,XDATALOOP
                DJNZ    R6,XDATALOOP
ENDIF

IF PPAGEENABLE <> 0
                MOV     PPAGE_SFR,#PPAGE
ENDIF

IF PDATALEN <> 0
                MOV     R0,#LOW (PDATASTART)
                MOV     R7,#LOW (PDATALEN)
                CLR     A
PDATALOOP:      MOVX    @R0,A
                INC     R0
                DJNZ    R7,PDATALOOP
ENDIF

IF IBPSTACK <> 0
EXTRN DATA (?C_IBP)

                MOV     ?C_IBP,#LOW IBPSTACKTOP
ENDIF

IF XBPSTACK <> 0
EXTRN DATA (?C_XBP)

                MOV     ?C_XBP,#HIGH XBPSTACKTOP
                MOV     ?C_XBP+1,#LOW XBPSTACKTOP
ENDIF

IF PBPSTACK <> 0
EXTRN DATA (?C_PBP)
                MOV     ?C_PBP,#LOW PBPSTACKTOP
ENDIF

                MOV     SP,#?STACK-1
; This code is required if you use L51_BANK.A51 with Banking Mode 4
; EXTRN CODE (?B_SWITCH0)
;               CALL    ?B_SWITCH0      ; init bank mechanism to code bank 0
                LJMP    ?C_START

                END
