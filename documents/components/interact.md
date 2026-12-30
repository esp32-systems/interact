# Interact

`source/components/interact`

The machine : memory, its devices, the picture, sound, joysticks, keyboard, tapes, and running at the right speed.

## Usage

```c
IFCSetROM(rom);                     // Before :
IFCInitialise();
IFCTapeInsert(name);                // Put a tape in, then turn it off and on, load it and run it
IFCBootStart(true,NULL);
bool ran = IFCUpdate();             // Call it all the time : it runs a frame when one is due
```

`interact_module.h` has the rest.

## Details

- **A frame is 262 lines of 127 cycles.** Each line runs the 8080, adds one to the counter at $3000, and moves the tape. A row of dots is drawn at the first of its three lines, if it isn't as it was.
- **The tape is the signal**, not a shortcut : the ROM's own code reads it, and so do programs with their own. It is quick because the machine runs flat out while the motor is on.
- **Waiting for a key** is when the ROM's KYWAIT has run in the last two frames.
- **Typing** holds a key for four frames, and waits until the ROM's variable says that it has been taken. After RETURN it waits until the screen is still.

## Files

| File in `src/` | |
| --- | --- |
| `interact_machine.c` | Memory, the devices' addresses, the 8080, a frame |
| `interact_run.c` | Frames at the right speed, pausing, starting a tape |
| `interact_video.c` | The picture |
| `interact_sound.c` | What the SN76477's pins are wired to, the one bit sound, and the samples |
| `interact_tape.c` | The tape's files, its signal, and what is written |
| `interact_keyboard.c` | The matrix, and typing |
| `interact_joystick.c` | The joysticks and their knobs |
