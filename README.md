# 🦛 Hungry Hungry Hippos — PIC18F8722 LED Game

A single-player arcade-style game built on the **PIC18F8722** microcontroller. Guide a growing hippo up an 8-LED strip to catch a blinking prize — while gravity keeps pulling you back down!

## Gameplay

| Mechanic | Description |
|----------|-------------|
| **Hippo** | Starts at the bottom LED and grows by one LED each round |
| **Prize** | Blinks at the top LED (500 ms period) |
| **Movement** | Press the button (RB0) to move up one square |
| **Gravity** | Pulls the hippo down one LED every 350 ms |
| **Scoring** | Each round starts at 100 pts, decreasing by 10 pts/sec |
| **Soft Reset** | After catching the prize — LEDs blink for 2 s, hippo grows |
| **Hard Reset** | When hippo would reach size 6, it resets to size 1 (score is kept) |

## Hardware

- **MCU:** PIC18F8722 running at 40 MHz (10 MHz crystal × 4 PLL)
- **LED Strip:** 8 LEDs on PORTD (active high)
- **Button:** Push-button on RB0 (INT0, falling-edge triggered)
- **Display:** 4× common-cathode 7-segment displays

### Pin Map

| Port | Function |
|------|----------|
| `PORTD[7:0]` | LED strip — bit 0 is the prize (top), bit 7 is the start (bottom) |
| `PORTB0` | Push-button input (INT0) |
| `PORTH[3:0]` | 7-segment cathode select (H3→D0 … H0→D3) |
| `PORTJ[7:0]` | 7-segment segment lines (A–G + DP) |

## Architecture

The entire game runs on a single **Timer0 interrupt** firing every **5 ms**:

- **Prize blink** — toggles visibility every 500 ms
- **Gravity** — moves hippo down every 350 ms
- **Score decay** — subtracts 10 points every 1 s
- **Soft-reset animation** — On-Off-On-Off-On blink over 2 s (400 ms per phase)

Button input uses **INT0** (external interrupt on RB0). The main loop only handles multiplexed 7-segment display refresh.

## Building

1. Open the project in **MPLAB X IDE**
2. Ensure the **XC8** compiler is installed
3. Select the *Simulator* or *UploadToBoard* configuration
4. Build & program

## License

[MIT](LICENSE)
