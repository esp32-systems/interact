# Limits

What isn't emulated, or isn't exactly.

## Not done

- **The Hector 2HR and later**, which have a Z80 and a finer picture. The Hector 1 and Victor Lambda are close enough to an Interact that most of their tapes run.
- **A second ROM** at $0800, the printer and the RS232 interface.

## Tapes that don't start

| | |
| --- | --- |
| `encerclement`, `reversi-othello` (Hector 1's), `basic3v2` (Victor's) | They load, and are then back at "DEPRESS L". They put something at $0800, where an Interact has nothing, so they need the French machine. The first two do the same in MAME |
| `le-desert-des-tartares` | It loads, but has nothing where the Interact's ROM starts a program. The same in MAME |

## The machine

No real Interact was measured. What is known is from the ROM's listing, and from what MAME's authors found out (`development/sources.md`).

- **The frame** is taken to be 262 lines of 127 cycles, 60.1 a second. MAME has 50 a second, as in France, but the ROM's listing says 60.
- **The 8080 is never made to wait** for the picture. Whether a real one is isn't known.
- **The sound's frequencies are those measured on a Hector**, which has the same parts. How the chip's envelope sounds is from its data sheet, and not from listening to one.
- **How loud** the chip, the one bit sound and the tape are, against each other, is a guess.
- **A knob** gives 0 to 128, from what the diagnostic tape shows.
- **When a write to the devices has other addresses** than the usual ones, it is taken to be the same, all through each 2K.

## Tapes

- **At fast speed there is no sound** while the tape turns.
- **A recording of a real tape** (`.wav`) can't be used.
