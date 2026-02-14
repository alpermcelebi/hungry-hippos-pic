/*
 * Hungry Hungry Hippos — LED Strip Game for PIC18F8722
 *
 * A single-player arcade-style game played on an 8-LED strip.
 * The player controls a "hippo" that must fight gravity to reach
 * a blinking prize at the top. Score is displayed on four
 * multiplexed 7-segment displays.
 *
 * Hardware:
 *   - PIC18F8722 @ 40 MHz (10 MHz crystal + 4x PLL)
 *   - PORTD: 8-LED strip (active high)
 *   - PORTB0: push-button input (active low, INT0)
 *   - PORTH[3:0]: 7-segment display cathode select
 *   - PORTJ[7:0]: 7-segment display segment lines
 *
 * Author: Alper Celebi
 */

/* ── PIC18F8722 Configuration ── */

#pragma config OSC = HSPLL   /* HS oscillator, PLL enabled (4 x FOSC1)     */
#pragma config FCMEN = OFF   /* Fail-Safe Clock Monitor disabled            */
#pragma config IESO = OFF    /* Oscillator Switchover disabled              */
#pragma config PWRT = OFF    /* Power-up Timer disabled                     */
#pragma config BOREN = OFF   /* Brown-out Reset disabled                    */
#pragma config WDT = OFF     /* Watchdog Timer disabled                     */
#pragma config LPT1OSC = OFF /* Timer1 higher-power mode                   */
#pragma config MCLRE = ON    /* MCLR pin enabled; RE3 input disabled       */
#pragma config LVP = OFF     /* Single-Supply ICSP disabled                */
#pragma config XINST = OFF   /* Legacy instruction mode                    */
#pragma config DEBUG = OFF   /* In-Circuit Debugger disabled               */

/* Timer & clock helpers */
#define KHZ 1000UL
#define MHZ (KHZ * KHZ)
#define _XTAL_FREQ (40UL * MHZ)

#include <xc.h>

/* ── Type Aliases ── */

typedef unsigned char uint8_t;
typedef unsigned int uint16_t;
typedef unsigned long uint32_t;
typedef signed char int8_t;
typedef signed int int16_t;
typedef signed long int32_t;

/* ── Constants ── */

/* 7-segment active-high patterns (common cathode, segments A-G) */
static const uint8_t digit_map[10] = {
    0b00111111, /* 0 */ 0b00000110, /* 1 */
    0b01011011, /* 2 */ 0b01001111, /* 3 */
    0b01100110, /* 4 */ 0b01101101, /* 5 */
    0b01111101, /* 6 */ 0b00000111, /* 7 */
    0b01111111, /* 8 */ 0b01101111  /* 9 */
};

/* ── Game State ── */

volatile uint8_t hippo_bottom = 7; /* bit position of hippo's lowest LED   */
volatile uint8_t hippo_size = 1; /* number of contiguous LEDs the hippo spans */
volatile uint8_t prize_visible = 1; /* toggles every 500 ms for blink effect */
volatile uint16_t total_score = 0;  /* accumulated score across all rounds  */
volatile uint8_t round_score =
    100; /* current round score (decreases over time) */

volatile uint16_t blink_timer = 0;   /* ms counter for prize blink (500 ms)  */
volatile uint16_t gravity_timer = 0; /* ms counter for gravity pull (350 ms) */
volatile uint16_t score_timer = 0;   /* ms counter for score decay (1000 ms) */

volatile uint8_t soft_reset_active = 0; /* flag: soft-reset blink in progress */
volatile uint16_t soft_reset_timer =
    0; /* ms counter within current blink phase */
volatile uint8_t soft_reset_phase =
    0; /* number of blink transitions completed */

/* ── Display ── */

/**
 * Drive 4-digit 7-segment display showing `score`.
 * Multiplexes each digit for ~5 ms (round-robin).
 */
void show_score(uint16_t score) {
  uint8_t digits[4];
  digits[0] = score % 10;          /* ones       */
  digits[1] = (score / 10) % 10;   /* tens       */
  digits[2] = (score / 100) % 10;  /* hundreds   */
  digits[3] = (score / 1000) % 10; /* thousands  */

  uint8_t i = 0;
  while (i < 4) {
    PORTJ = digit_map[digits[i]];
    PORTH = (1 << (3 - i)); /* enable one cathode */
    __delay_ms(5);
    PORTH = 0x00; /* blank before switching */
    i++;
  }
}

/* ── Game Logic ── */

void update_game_state(void);

/**
 * Begin a soft reset: all LEDs ON, then blink On-Off-On-Off-On
 * over 2 seconds (400 ms per phase). Handled inside TMR0 ISR.
 */
void soft_reset(void) {
  PORTD = 0xFF;
  soft_reset_active = 1;
  soft_reset_timer = 0;
  soft_reset_phase = 0;
}

/**
 * Render hippo + prize on the LED strip (PORTD) and check
 * whether the hippo has reached the prize.
 */
void update_game_state(void) {
  PORTD = 0x00;

  /* Draw hippo (contiguous block of hippo_size LEDs) */
  for (uint8_t i = 0; i < hippo_size; i++) {
    int8_t pos = hippo_bottom - i;
    if (pos >= 0 && pos < 8) {
      PORTD |= (1 << pos);
    }
  }

  /* Draw prize (bit 0 = top LED) if currently visible */
  if (prize_visible) {
    PORTD |= 0x01;
  }

  /* Check if the hippo reached the prize */
  if ((hippo_bottom - (hippo_size - 1)) == 0) {
    total_score += round_score;
    soft_reset();
  }
}

/* ── Interrupt Service Routine ── */

__interrupt(high_priority) void HandleInterrupt(void) {

  /* ── INT0: button press → move hippo up one square ── */
  if (INTCONbits.INT0IF) {
    if (hippo_bottom > (hippo_size - 1)) {
      hippo_bottom--;
    }
    INTCONbits.INT0IF = 0;
  }

  /* ── TMR0: fires every ~5 ms ── */
  if (INTCONbits.TMR0IF) {
    /* Reload timer for next 5 ms tick */
    TMR0H = 0b00111100;
    TMR0L = 0b10011011;

    /* --- Soft-reset blink sequence --- */
    if (soft_reset_active) {
      soft_reset_timer += 5;
      if (soft_reset_timer >= 400) {
        soft_reset_timer = 0;
        soft_reset_phase++;

        if (soft_reset_phase % 2 == 1) {
          PORTD = 0x00; /* OFF phase */
        } else {
          PORTD = 0xFF; /* ON phase  */
        }

        /* After 5 transitions the 2-second blink is done */
        if (soft_reset_phase >= 5) {
          soft_reset_active = 0;

          hippo_size++;
          if (hippo_size >= 6)
            hippo_size = 1; /* hard reset */

          hippo_bottom = 7;
          round_score = 100;
          prize_visible = 1;
          blink_timer = 0;
          gravity_timer = 0;
          score_timer = 0;
        }
      }

      INTCONbits.TMR0IF = 0;
      return;
    }

    /* --- Normal gameplay timers --- */
    blink_timer += 5;
    gravity_timer += 5;
    score_timer += 5;

    /* Prize blink every 500 ms */
    if (blink_timer >= 500) {
      prize_visible ^= 1;
      blink_timer = 0;
    }

    /* Gravity pulls hippo down every 350 ms */
    if (gravity_timer >= 350) {
      if ((hippo_bottom + 1) < 8) {
        hippo_bottom++;
      }
      gravity_timer = 0;
    }

    /* Round score decreases by 10 every second */
    if (score_timer >= 1000) {
      if (round_score >= 10)
        round_score -= 10;
      score_timer = 0;
    }

    update_game_state();
    INTCONbits.TMR0IF = 0;
  }
}

/* ── Entry Point ── */

void main(void) {
  /* I/O direction */
  TRISD = 0x00;         /* PORTD all outputs (LED strip)        */
  TRISBbits.TRISB0 = 1; /* RB0 input (push-button)              */
  TRISH = 0x00;         /* PORTH outputs (7-seg cathode select) */
  TRISJ = 0x00;         /* PORTJ outputs (7-seg segments)       */

  /* Initial state */
  PORTD = 0x00;
  PORTH = 0x0F;
  PORTJ = 0x00;

  /* Show 0000 on the displays and wait 1 second before starting */
  show_score(0);
  __delay_ms(1000);

  /* Enable interrupts */
  INTCONbits.GIE = 1;    /* Global interrupt enable              */
  INTCONbits.PEIE = 1;   /* Peripheral interrupt enable          */
  INTCONbits.INT0IE = 1; /* INT0 (button) enable                 */
  INTCONbits.INT0IF = 0;
  INTCON2bits.INTEDG0 = 0; /* Trigger on falling edge              */

  /* Timer0: 16-bit mode, no prescaler, internal clock */
  T0CON = 0b10000000;
  T0CONbits.PSA = 1;
  TMR0H = 0b00111100;
  TMR0L = 0b10011011;

  INTCONbits.TMR0IE = 1; /* Timer0 interrupt enable              */
  INTCONbits.TMR0IF = 0;

  /* Main loop: continuously refresh the 7-segment score display */
  while (1) {
    show_score(total_score);
  }
}