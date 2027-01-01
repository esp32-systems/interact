# Using the Interact Family Computer emulator

This emulates the Interact Family Computer. It runs on the Olimex ESP32-P4-PC board, and on a PC with Linux or Windows.

`install.md` has how to install a ready made version. `roms.md` has the ROM it needs.

## Building it

For the PC it needs CMake, a C compiler, SDL3 and libcurl. For the board it needs PlatformIO.

```
make -C source/interact run          build it for the PC, and run it with disks/ as its storage
make -C source/interact emulator     only build it : build/interact
make -C source/interact upload       build it for the board, and send it over USB-C
make -C source/interact compile      only build that
```

`disks/` isn't in the repository : put tapes there.

Options go after `ARGS=`, in quotes : `make -C source/interact run ARGS="-load hangman.cin"`.

## Starting

"DEPRESS L TO LOAD TAPE" appears. There is nothing else in the machine : BASIC is on a tape too.

**The quickest way** : Ctrl-F11 for the menu, "Tape" to choose one, then "Load and run the tape". It presses L for you.

After the reset button, the ROM also offers "R TO RESTART" if there is a program in memory.

## Options

| Option | Does |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <tape>` | Put a tape in, load it, and run it |
| `-tape <tape>` | Only put it in. `-` is none |
| `-realtape` | Tapes at their real speed |
| `-memory <16 or 48>` | How much, in K |
| `-type <text>` | Type this, once a tape that `-load` loads is running. `\n` is RETURN |
| `-speed <n>` | Run at n times the speed, 1 to 16. 0 or `max` is as fast as it will go |
| `-frames <n>` | Close after n frames (a 60th of a second each) |
| `-screenshot <file>` | Save the display, as a PPM file, when it closes |
| `-dump <file>` | Save the memory from $4000, the registers and the sound's settings, when it closes |
| `-control [port]` | Listen for `control.py` on TCP port 6565, or another |
| `-debug` | Start in the debugger, stopped |
| `-headless` | No window or sound |
| `-storage <dir>` | The storage directory, instead of the current one |

`build/interact --help` lists them all.

```
build/interact -storage disks -load hangman.cin
build/interact -headless -storage disks -load basic.cin -type 'PRINT 6*7\n' -speed 0 -frames 5000 -screenshot out.ppm
```

## Keys

| Key | Does |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger : stop, and run again |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Restart : turn it off and on, clearing the memory |
| Ctrl-Backspace | The reset button, which keeps the memory |
| Backspace, or Delete | BACK SPACE |
| Caps Lock | SHIFT LOCK |
| Left Ctrl | CONTROL |

The other keys give what is printed on them (on a US keyboard), if the Interact has it. `#`, `&` and `@` aren't on it.

The ROM takes a key only when it is the only one down, so quick typing can lose some, as on a real one.

## Joysticks

Each has a knob, which some games use instead of the stick. A game for one player usually has the left hand one. If it wants the other, change "First joystick" in the menu.

| | First player | Second player |
| --- | --- | --- |
| Gamepad | The first | The second |
| Keyboard | The arrow keys | 8 4 6 2 on the numeric pad |
| Fire | Any of A B X Y, right Ctrl, right Alt | Any of A B X Y, 0 on the numeric pad |
| Knob | The right stick or the shoulder buttons, Page Up and Page Down, or the mouse | The right stick or the shoulder buttons, 7 and 9 on the numeric pad |

The mouse's left button is fire as well.

## The menu

Ctrl-F11 opens it over the display, and the Interact stops until it is closed. Up and Down choose, Left and Right change, Return does it, and Ctrl-F11 or Escape closes it. In a list Page Up and Page Down move faster, a letter goes to the next name that starts with it, and Escape goes back.

| Item | |
| --- | --- |
| Restart | Turn it off and on, clearing the memory |
| Reset button | It keeps the memory |
| Tape | Put one in, or take it out |
| Load and run the tape | The one that is in, from its start, or if there is none it asks for one. The Interact is restarted first |
| Rewind | To the start. It shows how far through it is |
| Tape speed | Fast (as fast as it will go while the tape turns), or Real |
| First joystick | Left hand, or Right hand |
| Memory | 48K, or 16K. It is restarted |
| Speed | Normal, 2, 4 or 8 times, or Turbo |
| Volume | |

The settings, and which tape is in, are kept in `interact.cfg` (on the SD card, in `/software/interact`).

## Tapes

- **`.cin` and `.k7`** are the same thing : the bytes that were on the tape.
- **A program can read more from its tape**, from where it stopped. To load something else, put that tape in with the menu, and then tell the program to load.
- **What a program saves goes on the end of `saves.k7`** (on the SD card, in `/software/interact`), and never on the tape that is in. To load it, put `saves.k7` in. It is read from its start, so rename it, or delete it, to begin another.

### BASIC

Level II BASIC, as it is found (`basic_lii.cin`), has a fault : **type `NEW` first**, or the first line of a program sends it back to "DEPRESS L". It does this in MAME too, as some of its memory wasn't saved right on the tape. Then :

```
NEW
10 PRINT "HELLO"
CSAVE
```

Put `saves.k7` in, and `CLOAD` gets it back.

## The debugger

Scroll Lock stops the 8080 and shows the debugger : the code around PC, the registers, the stack and memory. Instructions have the Z80's names.

| Key | |
| --- | --- |
| F5, Escape, Scroll Lock | Run (until Scroll Lock or a breakpoint) |
| F7 | Step one instruction |
| F8 | Step over |
| F9 | Set a breakpoint at the code address |
| F2 | Code address back to PC |
| F1 | Restart |
| 0-9, A-F | Type a code address ; with SHIFT or CTRL, the memory address |
| Up, Down | The memory, a screenful back or on |
| TAB (held) | Show the Interact's display |

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py try game.cin         copy a tape to the SD card, and load it
control.py type 'PRINT 6*7\n'   type
control.py shot                 save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
