# SUPER MARIO ENGINE - SPEC (single source of truth)

Paste this file + PROGRESS.md at the start of every new chat, plus the interface
comments of any file the next module depends on. Do NOT paste whole source files.

## 1. Build and run
- `build.bat`  =  `nasm -f bin -I src/ src\mario.asm -o MARIO.COM -l mario.lst`
- DOSBox: `mount c <project folder>`, `c:`, `MARIO`.
- In dosbox.conf set `[cpu] cycles=max` (default 3000 cycles/ms is far too slow
  for a full-screen redraw every frame).

## 2. Files (one include file per area; one module per chat message)
| file | module(s) | contents |
|---|---|---|
| src/mario.asm | 1, 15 | ORG 100h, start (setup, EnterTitle, main loop WaitTick -> RunState), ExitToDos, unused ShowColourTest |
| src/constants.inc | 1 | every EQU, PUTPIXEL / FILLRECT macros |
| src/data.inc | 1 | all variables grouped: hero, score, clock, keys, enemies, strings, palette, map_work |
| src/video.inc | 2, 5 | mode 13h, palette, frame buffer, PutPixel, FillRect, ClearBuffer, Present |
| src/map.inc | 3 | DecodeHex, ResetMap, GetTile, SetTile, DrawTile, DrawMap |
| src/level.inc | 3 | 60x12 level as readable text (decoded to tile codes at start) |
| src/art.inc | 3, 4 | tile bitmaps (and later sprite bitmaps) as readable hex text |
| src/sprites.inc | 4 | DrawSprite (planned) |
| src/input.inc | 7 | keyboard ISR, key_state table |
| src/timer.inc | 8 | InstallTimer, RemoveTimer, TimerISR (INT 08h, 30 Hz), WaitTick, one-second clock |
| src/camera.inc | 6 | InitCamera, UpdateCamera |
| src/hero.inc | 9 | InitHero, UpdateHero (input, jump, gravity), DrawHero, HeroBox |
| src/collision.inc | 10 | TileSolid, HeroMoveX/Y (pixel stepping), RectOverlap (the HitBlock stub was deleted in Module 12) |
| src/bodies.inc | 11 | shared body movement: BodyGrounded, BodyColumnBlocked, BodyMoveX, BodyMoveY, EnemiesOverlap |
| src/enemies.inc | 11 | InitEnemies, EnemyBump, UpdateOneEnemy, UpdateEnemies, DrawEnemies, enemy start table |
| src/combat.inc | 11 | HeroTouchesEnemy, StompTest, StompScore, StompBounce, KickShell, ResolveEnemies, stomp_points table |
| src/blocks.inc | 12 | HitBlock, StartBump, StartCoinPop, HeroTouchesTile, CollectCoins, FlagPoints, CheckFlag |
| src/items.inc | 12 | NewItem, InitItems, UpdateItems, DrawItems, CollectMushrooms (mushroom, coin pop, bump records) |
| src/rules.inc | 11-13 | HurtHero, GrowHero, CountTimers (frame step 6), CheckHeroFlags (frame step 7) |
| src/hud.inc | 13 | AddScore (ADD/ADC + clamp), AddLife, AddCoin, DrawChar, DrawText, DrawNumber, DrawNumber32, DrawHUD |
| src/font.inc | 13 | 8x8 font: 0-9, A-Z, space - : ! x >, two hearts (included from hud.inc) |
| src/screens.inc | 14 | DrawBox, GlyphAddress, DrawCharScaled, StrLen, DrawTextScaled, DrawTextCentered, DrawNumberScaled, DrawScoreScaled, DrawBrickBorder, DrawWorld, DrawStatusBar, DrawTitleStatic, DrawTitleMenu, DrawPauseBox, DrawLifeLostScreen, DrawGameOverScreen, DrawCompleteScreen, screen texts |
| src/states.inc | 14, 15 | ReadKeys, SyncKeys, KeyPressed (+JPRESS macro), RunState, EnterXxx / StateXxx of the 9 states, NewGame, StartLevel, DebugKeys, state_table (jump table) |

## 3. Memory
- .COM: CS = DS = ES = SS = one 64 KB segment, code at 100h, stack at the top.
- Frame buffer: second segment, 64,000 bytes, allocated at start with INT 21h
  (AH=4Ah shrink own block to 64 KB, then AH=48h allocate 4000 paragraphs);
  segment stored in `fb_seg`; freed in ExitToDos. All drawing procedures write there.
- Two maps: `map_orig` (never changed) and `map_work` (gameplay changes it).
  ResetMap = one REP MOVSW.
- Art and level are source text ('.' and hex digits). `DecodeHex` converts each
  block in place ONCE at start, so at run time they are plain byte tables.

## 4. Calling convention (whole project)
- Inputs: pushed on the stack left to right, one word each. Callee removes them
  (`ret 2*n`). Inside: `push bp / mov bp,sp`; `[bp+4]` = LAST pushed input.
- Return value: AX (or AL), or carry flag for yes/no, stated in the header comment.
- Preserve every register not returned (use PUSHA/POPA or explicit push/pop).
- Every procedure has a header: name, purpose, inputs, outputs, registers changed.

## 5. Coordinates and numbers
- World pixels: x 0..959, y 0..191 (12 rows x 16). screen_x = world_x - camera_x.
- Velocities are signed 8.8 (high byte = pixels/tick). hero_feet_y is unsigned 8.8 (y is 0..255).
  X does NOT fit 8.8 (level is 960 wide): x is 16.8 = word of WHOLE pixels (hero_x, signed) + fraction
  byte (hero_xf). Draw and test collisions with whole pixels only.
- Hitbox: 12 wide at hero_x+2 (HB_OFF/HB_W), height 16 Small / 32 Super; bottom row = feet-1.
- hero_feet_y = y just below the feet; y_top = hero_feet_y - height (16 Small, 32 Super).
- GetTile(px,py): px outside 0..959 = solid wall; py < 0 or >= 192 = sky (pit).
- Pit death: top of Mario's body y >= PIT_Y (192).
- Score: 32-bit (`dd`), added with ADD/ADC, clamped to 999999.

## 6. Data layouts
Colours (palette index): 0 black/transparent, 1 sky, 2 green, 3 brick orange,
4 light green, 5 dark green, 6 "?" orange, 7 yellow, 8 red, 9 skin, A brown,
B white, C tan, D blue, E dark brown, F outline black.

Enemy record, ENEMY_SIZE = 12 bytes (item_table uses the same layout: IT_MUSH 1, IT_COINPOP 2, IT_BUMP 3):
| off | size | field |
|---|---|---|
| 0 | b | type: 0 none, 1 Goomba, 2 Koopa, 3 shell |
| 1 | b | state: 0 inactive, 1 walking, 2 flat (Goomba timer), 3 shell still, 4 shell sliding |
| 2 | w | x (WHOLE world pixels, signed word; fraction in byte 11) |
| 4 | w | y (8.8, world, top edge) |
| 6 | w | vx (8.8, signed) |
| 8 | w | vy (8.8, signed) |
| 10 | b | timer (flat display / shell grace frames; items: animation frames) |
| 11 | b | x fraction (1/256 px), so x is 16.8 like hero_x |

Key table: `key_state[128]`, 1 = held, index = scan code with bit 7 cleared.
Sprite flags (Module 4): bit0 mirror, bit1 tall (16x32), bit2 dither (blink).

## 7. Planned interfaces (inputs pushed in the order written)
- DONE  AllocFrameBuffer, FreeFrameBuffer, SetVideoMode13, SetTextMode, SetPalette,
        ClearBuffer(colour), Present, PutPixel(x,y,colour), FillRect(x,y,w,h,colour),
        DecodeHex(addr,count), ResetMap, GetTile(px,py)->AX, SetTile(px,py,tile),
        DrawTile(x,y,tile), DrawMap(camera_x)
- DONE  DrawSprite(x,y,addr,flags)  flags: SPR_MIRROR=1, SPR_TALL=2, SPR_DITHER=4; colour 0 transparent;
        macro DRAWSPRITE x,y,addr,flags; sprite art labels spr_* in sprites.inc (decode with
        DecodeHex(sprite_art, SPRITE_ART_BYTES))
        InstallKeyboard / RemoveKeyboard (no inputs), IsKeyDown(scan)->AL; RemoveKeyboard is
        called first in ExitToDos; macros JKEY scan,label and KEYMOVE scan,var,delta (test helpers)
- DONE  InstallTimer / RemoveTimer (no inputs; RemoveTimer safe when not installed, called in ExitToDos),
        WaitTick (30 ticks/s; if a frame is late the missed ticks are dropped, not caught up),
        TimerISR chains to the old BIOS INT 08h at 18.2 Hz (accumulator) so the DOS clock stays right
        InitCamera, UpdateCamera: camera_x := min(CAM_MAX, max(camera_x, hero_x - 152)) (never scrolls back)
        InitHero, UpdateHero (saves hero_prev_feet_y at its start; does NOT count hero_invuln any more), DrawHero, HeroBox -> AX=x BX=y CX=w DX=h
        TileSolid(px,py)->CF, RectOverlap(x1,y1,w1,h1,x2,y2,w2,h2)->CF (sizes >= 1)
        HeroMoveX / HeroMoveY / HeroRowBlocked / HeroColumnBlocked (internal to collision.inc)
        UpdateHero sets hero_dead=1 when the body top >= PIT_Y; hero_dead freezes UpdateHero.
- DONE (Modules 11-13, tested in a Python x86 simulator, not yet in DOSBox)
        InitEnemies, UpdateEnemies, DrawEnemies, ResolveEnemies (all no inputs, no registers changed)
        UpdateOneEnemy(ptr), EnemyBump(ptr), HeroTouchesEnemy(ptr)->CF, StompTest(ptr)->CF, KickShell(ptr)
        StompScore, StompBounce (no inputs)
        BodyGrounded(ptr)->CF, BodyColumnBlocked(ptr,px,ledge)->CF, BodyMoveX(ptr,ledge)->CF turned,
        BodyMoveY(ptr)->CF grounded, EnemiesOverlap(ptrA,ptrB)->CF
        HitBlock(px,py), StartBump(tx,ty,tile), StartCoinPop(x,y), HeroTouchesTile(tile)->CF,AX=px,BX=py
        CollectCoins, FlagPoints(row)->AX, CheckFlag
        NewItem(type)->CF,AX=record, InitItems, UpdateItems, DrawItems, CollectMushrooms
        HurtHero, GrowHero->CF (0 = no room above the head), CountTimers, CheckHeroFlags
        AddScore(low,high), AddLife, AddCoin
        DrawChar(x,y,ch,colour), DrawText(x,y,addr,colour), DrawNumber(x,y,value,digits,colour),
        DrawNumber32(x,y,low,high,digits,colour), DrawHUD
- DONE (Modules 14-15; run in an emulator on the real MARIO.COM, see PROGRESS.md)
        ReadKeys, SyncKeys (no inputs), KeyPressed(scan)->AL (edge: down now, up last frame), macro JPRESS scan,label
        RunState (no inputs: ReadKeys, then CALL WORD [state_table + 2*game_state])
        EnterTitle/StateTitle, StatePlaying, EnterPaused/StatePaused, EnterDying/StateDying, EnterLifeLost/StateLifeLost,
        EnterWin/StateWin, EnterComplete/StateComplete, EnterGameOver/StateGameOver, EnterExit/StateExit (all no inputs,
        no registers changed), NewGame, StartLevel (no inputs), DebugKeys (no inputs)
        DrawBox(x,y,w,h,fill,border), GlyphAddress(ch)->AX, DrawCharScaled(x,y,ch,colour,scale),
        StrLen(addr)->AX, DrawTextScaled(x,y,addr,colour,scale), DrawTextCentered(y,addr,colour,scale),
        DrawNumberScaled(x,y,value,digits,colour,scale), DrawScoreScaled(x,y,low,high,colour,scale)
        DrawBrickBorder, DrawWorld, DrawStatusBar, DrawTitleStatic, DrawTitleMenu, DrawPauseBox,
        DrawLifeLostScreen, DrawGameOverScreen, DrawCompleteScreen (no inputs, no registers changed)

## 8. Frame order while PLAYING (manual 5.13)
wait tick -> read keys -> update Mario -> update enemies/shells/mushrooms ->
resolve Mario vs enemies/items/blocks -> invulnerability (clock runs in the timer ISR) -> death/flag
check -> camera -> clear buffer, draw map, items, enemies, Mario, HUD, black
strip y>=192 -> Present.

## 9. Level 1-1 (src/level.inc) - meets manual 5.15
- Pits: cols 23-24 and 41-43. Pipes: cols 29-30 (2 high), 36-37 (3 high).
- "?" blocks (row 5): mushroom at cols 10 and 47; coin at cols 16, 27, 39.
- Brick groups (row 5): cols 13-19 (6 bricks), cols 45-49 (4 bricks); brick platform row 7, cols 32-34.
- Free coins (10): row 7 cols 22-25, row 7 cols 41-43, row 5 cols 32-34.
- Stairs: cols 50-53 (heights 1-4). Flag pole: col 57, rows 2-8, base block row 9.
- All blocks/coins sit at rows 5-7: reachable with the 60 px jump (feet rise 48 px to row 7).
- Planned enemy start columns (Module 11): Goombas 18, 26, 34, 48; Koopas 31, 46.
  Mario starts at world x = 32, feet on row 9.

## 10. Things to state in the README
- Art and level are stored as readable text and decoded once at start (DecodeHex).
- Frame buffer in a separate DOS-allocated segment (not above the program by guess).
- Row 0 of the map is the HUD strip and is not drawn from the map.
- DOSBox needs cycles=max.
- Debug keys in the TEMPORARY GameLoopTest (mario.asm): M stair block, R restart level, H Small/Super, I blink.
  Debug marks: yellow bar in row 0 = time_left pixels, red square = hero_dead, green/red box at x=200 = RectOverlap test.

## 11. Notes added by Modules 11-13
- HitBlock is called from inside HeroMoveY (frame step 3) because that is where the head bump is
  detected; everything else of manual step 5 is in ResolveEnemies, CollectCoins, CollectMushrooms.
- hero_dead, level_won, time_up, flag_row are the flags Module 15 must react to. Flag points are
  already added by CheckFlag; Module 15 only adds the time bonus (AddScore works for it).
- Stomp: hero_vy > 0 (read once at the start of ResolveEnemies) and previous feet row <=
  enemy_y + 9. Enemy hitbox = 12 x 14 at (x+2, y+2).
- Shell grace (EN_TIMER = 8) is also used for a freshly stomped shell, so it cannot be kicked by
  the stomp bounce. Kick by stomping a still shell: +400, bounce, no chain change.
- The Koopa art faces LEFT (KOOPA_ART_LEFT = 1 in enemies.inc); change to 0 if it looks wrong.
- Debug keys in the harness: C (+99 coins), T (time_left := 5), S (+100,000 points, extra).

## 12. Notes added by Modules 14-15
- Jump table `state_table` (end of states.inc): 9 words in the order of STATE_TITLE..STATE_EXIT. Main loop:
  WaitTick -> RunState -> leave when game_state = STATE_EXIT -> ExitToDos (only exit).
- Edge detection: ReadKeys (once per frame, inside RunState) does key_prev := key_now, key_now := key_state.
  KeyPressed = down in key_now and up in key_prev. Hero movement still uses the level table (IsKeyDown).
- clock_running (data.inc) is 1 only while PLAYING; TimerISR counts seconds only when it is 1 (timer.inc edit).
- state_timer counts frames in the current state. Timings (constants.inc): LIFELOST_TICKS 60, DEATH_TICKS 45
  (+ Mario off screen, max DEATH_MAX_TICKS 150), WIN: slide until the foot of the pole, then 30 ticks.
- Step 7 priority: level_won first (flag points were already added once by CheckFlag), then hero_dead / time_up.
- StartLevel resets everything for a level (new game and new life); NewGame = score 0, coins 0, lives 3 + StartLevel.
  SyncKeys replaces "clear the previous-key table": a held key is not a new press after a restart.
- Death uses its own signed position death_y/death_yf and speed death_vy (hero_feet_y is unsigned 8.8 and could
  not go above the screen). Pit death = top of body >= PIT_Y when the state is entered: no hop.
- Win: Mario snapped to hero_x = WIN_POLE_X, slides at WIN_SLIDE_SPEED to WIN_BASE_FEET, walks 12 px, disappears.
  EnterComplete: score_before := score, time_bonus := time_left*50, AddScore(time_bonus, 0) once.
- Pause draws the box once over the last playing picture; nothing is updated or redrawn while paused.
- Font: '+' '=' '#' '|' ',' were added (font.inc indexes 44..48, font_special in hud.inc, FONT_SPECIAL_N = 13).
- Debug keys (PLAYING only): C +99 coins, T time_left := 5, S +100,000 points, F Mario to column 56 in the air.
- The old harness keys M R H I and TestNewGame/TestDebugKeys/GameLoopTest were deleted (python sim scripts that
  call TestNewGame must call StartLevel instead).
