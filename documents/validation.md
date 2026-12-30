# Validation

Programs from outside that were tried, and what was seen. On 30th December 2026, on the PC but for the next part.

## On the board

- `hangman` and `grenouille` load in a few seconds and run at full speed, 60.1 frames a second, all of them drawn. That is 40% of core 0 for the first and 64% for the second, which moves most of its picture. Flat out, `hangman` is 10.7 times real speed.
- BASIC : a program was typed in, run, saved to the card, and loaded again.
- The owner tried it, and it works.
- The other tapes, gamepads and the mouse weren't tried there.

## The 8080

It passes `TST8080`, `CPUTEST` and `8080EXM`, all of it.

## Tapes

All 61 that were at hand were loaded, and the picture was compared with MAME 0.289's, dot by dot, about 90 seconds after loading (`source/tests/mame/compare.py`) :

| | |
| --- | --- |
| 51 | The same |
| 5 | The same picture, but something in it moves or is random : `backgammon` (two copies, its dice), `compucolor` (its cursor flashes, so it is sometimes the same), `galaxius`, `grenouille` |
| 1 | `outpost` : its title and its demonstration take turns, so it seems, and each had a different one |
| 3 | `basic3v2`, `credits-sans-imprimante`, `dogfight` (Hector 1's) : MAME can't read the files, which start with the leader as bytes. Two run here. `basic3v2` doesn't (`limits.md`) |
| 1 | `knockdown` (Hector 1's) : MAME refuses the file. Here it was only seen to give the same with either memory and either speed |

Of the 51, three are the same in that neither starts them (`limits.md`).

Each was also loaded at the real speed, and with 16K. The real speed gave the same picture, apart from those that move. With 16K only `credits-avec-imprimante` and `basic3v2` differ.

**On the PC the games were left at their first screens, so they weren't played.**

## The rest

- The diagnostic tape's keyboard, key and joystick checks are right, and its ROM and RAM checks come back to the menu. Its sound check waits for more of the tape than is in the file.
- BASIC : a program was typed in, run, saved with `CSAVE`, and loaded again with `CLOAD`.
- The sound chip, set in 11 ways, gives the frequencies that were measured on a Hector, within 3%.
- The Windows version was run under Wine with `hangman` : its picture and memory were the same as the Linux one's. It hasn't been run on Windows, or with its window open.
