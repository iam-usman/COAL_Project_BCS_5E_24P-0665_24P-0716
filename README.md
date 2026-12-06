# SUPER MARIO ENGINE  (EL2003 COAL semester project)

A Super Mario style platform game (level 1-1) written in 16-bit x86 assembly (NASM), as a `.COM` program for DOSBox.
VGA mode 13h, no libraries, no C, our own keyboard and timer interrupt handlers, stack parameters.

## Team (Group 10)
| Member | Roll no. | Modules built |
|---|---|---|
| Muhammad Usman | 24P-0665 | *(fill in)* |
| Abdul Muqeet | 24P-0716 | *(fill in)* |

## Build and run
- Linux: `./build.sh`  (runs `nasm -f bin -I src/ src/mario.asm -o MARIO.COM -l mario.lst`)
- Windows: `build.bat` (same NASM command)
- DOSBox: in `dosbox.conf` set `[cpu]` `cycles=max`, then
  `mount c <project folder>`, `c:`, `MARIO`.

## Controls
| Key | Scan code | Action |
|---|---|---|
| Left / Right | 4Bh / 4Dh | walk |
| Left Shift | 2Ah | run (while moving) |
| Space | 39h | jump (hold = higher, tap = short hop, no double jump) |
| Up / Down | 48h / 50h | move the menu highlight (title) |
| Enter | 1Ch | select (title), continue (Level Complete, Game Over) |
| P | 19h | pause / resume |
| Esc | 01h | playing or paused -> title; title -> exit |

## Debug keys (work only while PLAYING)
| Key | Effect |
|---|---|
| C | +99 coins (the next coin gives +1 life, counter back to 00) |
| T | time_left := 5 (clock runs out in 5 s) |
| S | score + 100,000 (tests the 999,999 clamp) |
| F | Mario to column 56, in the air: hold Right for the top of the pole (5000), or let him land and jump at the pole (100) |

## Memory choices
- `.COM`: one 64 KB segment (code at 100h, data after the code, stack at the top).
- Frame buffer: a second 64,000-byte segment, allocated with INT 21h AH=4Ah (shrink our block) and AH=48h, freed in `ExitToDos`. All drawing goes there; `Present` copies it to A000h with one REP MOVSW.
- Two copies of the map: `map_orig` (never changed) and `map_work` (gameplay changes it); `ResetMap` restores it with one REP MOVSW.
- Art and level are stored as readable text (`.` and hex digits) and decoded once at start (`DecodeHex`).
- Keyboard: own INT 09h handler fills `key_state[128]`; timer: own INT 08h handler at 30 Hz (PIT divisor 39772) chains to the BIOS at 18.2 Hz so the DOS clock stays right. Both are restored on exit.

## Game states and the jump table
`game_state` holds one of nine numbers. The main loop is only: `WaitTick` -> `RunState` -> repeat until `STATE_EXIT`, then `ExitToDos`.
`RunState` takes a key snapshot and executes `call word [state_table + 2*game_state]`: `state_table` has nine addresses in the order of the numbers.

| # | State | What it does |
|---|---|---|
| 0 | TITLE | Menu (Up/Down, Enter). START GAME -> `NewGame`; EXIT or Esc -> EXIT |
| 1 | PLAYING | The 10-step frame of the manual; P -> PAUSED, Esc -> TITLE, hero dead / time up -> DYING, flag -> WIN |
| 2 | PAUSED | Picture frozen with a box; clock and everything else frozen; P resumes, Esc -> TITLE |
| 3 | DYING | Small jumping Mario hops about 48 px then falls off the screen, no collisions (a pit death only falls); lives - 1; then LIFE LOST or GAME OVER |
| 4 | LIFE LOST | "WORLD 1-1, Mario x lives" for 2 s, then `StartLevel` -> PLAYING |
| 5 | WIN | Mario snaps to the pole, slides down, walks a few pixels and disappears (30 ticks) -> COMPLETE |
| 6 | COMPLETE | Level Complete screen; time bonus = time left x 50 added once; Enter -> TITLE |
| 7 | GAME OVER | Final score, coins, time; Enter -> TITLE |
| 8 | EXIT | `ExitToDos`: restore keyboard, timer and PIT rate, text mode, free memory, return to DOS |

Menus and the P / Enter / Esc keys use **edge detection** (a key counts only in the frame where it goes from up to down: `key_now` / `key_prev` snapshot). The level clock is counted by the timer interrupt only while `clock_running = 1`.
`StartLevel` resets map, enemies, items, Mario, camera, clock and all flags; `NewGame` also sets score 0, coins 0, lives 3.

## Deviations from the manual
- The font is upper case only, so all screen texts are in capitals ("FINAL SCORE:", "PRESS ENTER ...").
- "Clear the previous-key table" is done as "copy the current keys into it" (`SyncKeys`), so a key that is still held does not count as a new press.
- Title text line is split in two lines (GROUP #10 / names) because one line is 320 px wide.
- GAME OVER "TIME:" shows the seconds left on the clock when Mario died.
- Flag points are added when the pole is touched (Module 12), the time bonus when LEVEL COMPLETE is entered; both go through `AddScore` (clamp 999,999).
- `HitBlock` runs inside Mario's movement step (earlier than manual step 5).

## Bonus features
None.

## Known limitations
- Frame timers count frames, so on a very slow computer the screens last longer than real time.
- Super Mario has only the standing picture (also used while sliding/walking in the win sequence).
- The Koopa art direction is a constant (`KOOPA_ART_LEFT`); change it if it looks wrong.
- Pause/Break key and Shift pressed before the program starts are not handled.
