# The ROM

The Interact needs one file, the 2K ROM that was in it. It isn't in the repository, or built in.

| File | Bytes | What it is | MAME's name (`interact`) | SHA-256 |
| --- | --- | --- | --- | --- |
| `interact.rom` | 2048 | $0000-$07FF | `interact.rom` | `e0888ba82382aabb7557aa4a3445e613bd7f33bae1af5ece211e2cb6bc9ffa82` |

## Where it goes

**`/systems/roms/interact/` on the SD card.** Make the directories, and put it there.

- If it is missing, or is the wrong size, the display says so. It starts by itself when it is there.
- Or send it from the PC to a board that is running, even one that is waiting for it : `python3 source/scripts/control.py roms`.
- **On the PC** the "SD card" is the `-storage` directory, so it is `systems/roms/interact/` in that. If it isn't there, `build/roms/interact/`, beside the program, is looked in. That is where `getroms.py` puts it.

If you have it under another name, or in a zip file, this finds it by its SHA-256 :

```
python3 source/scripts/getroms.py <directory or .zip>
```

Only its size is checked when the emulator starts, so another version would be tried. Typing, `-load` and "Load and run the tape" depend on addresses in this one.

## May it be published?

Nothing was found that says so. The same goes for the tapes.
