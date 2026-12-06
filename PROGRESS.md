# PROGRESS

Update this file at the end of every chat. A new chat only needs SPEC.md + this file.

| # | Module | Status |
|---|---|---|
| 1 | Skeleton, constants, data, clean exit | written, build and run OK in DOSBox |
| 2 | Video mode 13h, palette, PutPixel, FillRect | written, run-checked OK in DOSBox |
| 3 | Level map, tiles, GetTile/SetTile, ResetMap | written, run-checked OK in DOSBox |
| 4 | Sprites (src/sprites.inc) | written, run-checked OK in DOSBox |
| 5 | Frame buffer (alloc, clear, present) | written, run-checked OK in DOSBox |
| 6 | Camera and scrolling | written, run-checked OK in DOSBox |
| 7 | Keyboard interrupt (src/input.inc) | written, run-checked OK in DOSBox |
| 8 | Timer and clock | written, run-checked OK in DOSBox |
| 9 | Hero physics | written, run-checked OK in DOSBox |
| 10 | Collision (tile + RectOverlap) | written, run-checked OK in DOSBox |
| 11 | Enemies and shells | written; logic tested in a Python x86 simulator; NOT yet run in DOSBox |
| 12 | Blocks, coins, mushroom, flag | written; same status |
| 13 | Score, HUD, hearts, font | written; same status |
| 14 | Game states and screens | written; assembled with NASM; whole MARIO.COM run in a CPU emulator; NOT yet run in DOSBox |
| 15 | Integration, death, win, restart, exit | written; same status |

## How the current build was checked
- Modules 1-10 (without 11-15): build (NASM, Ubuntu, ./build.sh) and run OK in DOSBox.
  - Modules 1-5 and 7: colour test, scrolling, M/R keys, sprites (mirror / dither / tall /
    clipping), keyboard (arrow keys, diagonals, ESC back to a working DOS prompt, second run).
  - Modules 6, 8, 9, 10: tested by the student in DOSBox after being written in a later chat
    (timer, camera, hero physics, tile collision). The exact new procedures and files are listed
    in SPEC.md section 2 and 7 and in the comment headers of timer.inc, camera.inc, hero.inc
    (and collision.inc if present).

## Next step (old, done by Modules 14-15)
1. Build Modules 11-13 with ./build.sh and run the DOSBox checklist (see the chat message).
   Fix anything NASM reports (the code could not be assembled by the author of this step).
2. Then Modules 14-15: states (title, playing, pause, dying, life lost, win sequence, level
   complete with time bonus, game over, restart, exit). They must react to hero_dead, time_up,
   level_won, flag_row, and reset score/coins/lives only on a NEW game.

## Known issues
- While our INT 09h handler is installed, INT 16h gets no keys: any "press a key" wait must
  happen before InstallKeyboard (the colour test already does).
- TestHarness in mario.asm is a game-loop test, not the final state machine (Module 14-15 replace
  it). It has debug keys M R H I (older) and C (+99 coins), T (time 5 s), S (+100,000 points); list
  them in the README.
- Koopa and shell sprites are 16x16 (assumption). Only spr_super_stand exists for the Super
  hero (16x32); Super walk/jump frames are still to do.
- SPR_* flags and the DRAWSPRITE / JKEY / KEYMOVE macros live in sprites.inc / input.inc,
  not in constants.inc.
- Pause key (E1 prefix) is ignored as a prefix and may briefly set keys 1Dh/45h (unused).
- If Shift is pressed before the program starts and released while it runs, the BIOS may think
  Shift is still held after exit (harmless in DOSBox).
- Any other known issues from Modules 6, 8, 9, 10 were written in the chat that produced them;
  merge them here if they are not in this file yet.

## Known issues after Modules 11-13
- Not assembled with NASM and not run in DOSBox by the author; it was run through a Python x86-16
  simulator of the real source (enemy movement, stomp/hurt/kick, shells, blocks, mushroom, coins,
  flag, score clamp, HUD font rendering) with all procedures stack-balanced.
- hero_invuln is now counted in CountTimers (step 6); the decrement was removed from UpdateHero.
- The level clock is decremented by the timer interrupt (Module 8), not in step 6. Result is the
  same, but it keeps running during any pause / death screen: Module 14-15 must freeze it
  (e.g. stop calling WaitTick-based logic and reset time_left) or accept that.
- HitBlock runs inside UpdateHero (step 3), so a mushroom / coin pop appears one step earlier than
  the manual's step 5.
- A mushroom is NOT collected while there is no room above Mario's head (stays on the map).
- Enemy standing on top of a block that is hit from below is not flipped (none in Level 1-1).
- Free coins and flag use whole tiles as hit areas (Mario's 12-pixel hitbox against a 16 x 16 tile).
- Koopa art direction is a guess from the bitmap (constant KOOPA_ART_LEFT).
- Super Mario has only the standing bitmap (see earlier note); H toggles hp for testing.

## Modules 14-15 (final step)
- Files: src/screens.inc (new), src/states.inc (new), src/mario.asm (rewritten), edits in constants.inc, data.inc,
  timer.inc (clock_running check), font.inc + hud.inc (5 new glyphs).
- How it was checked: assembled with NASM 2.16 (no errors); the real MARIO.COM was run headless in a Unicorn
  real-mode CPU emulator with scripted keys and timer ticks (title menu, START, Esc held, pause with P held and
  frozen clock, death by Goomba, pit death as Super, clock 0, Game Over -> title -> new game 0/0/3, flag at row 4 and
  row 7, flag points once, bonus time_left*50, clamp 999,999, exit by menu and by Esc: INT 08h/09h vectors, PIT
  divisor 0, text mode and freed memory verified, random-key run of 2,500 frames: stack pointer identical every frame).
  Screens were saved as pictures and looked at. DOSBox has NOT been used by the author: run the checklist.
- Known issues: see below.

## Known issues after Modules 14-15
- Frame timers (life lost 2 s, death 1.5 s, win) count frames: on a slow computer they last longer than real time.
- Win slide from low on the pole is short (feet start near the foot of the pole); from the top it takes about 1 s.
- Super Mario in the win sequence uses spr_super_stand (only Super picture); no walking picture.
- GAME OVER shows "TIME:" = seconds left on the clock when Mario died (0 after a time-up death).
- A dying Mario hit at a very high point needs longer than 45 ticks to leave the screen (animation waits for him).
- Esc during the death / life-lost / win screens is ignored (manual table has no Esc there).
- Pause key (E1 prefix), Shift-at-start issues: see earlier list. tests_python_sim scripts use the deleted TestNewGame.
- Unused: dbg_c_held, dbg_s_held, dbg_h_held, msg_map_help in data.inc; ShowColourTest in mario.asm.
