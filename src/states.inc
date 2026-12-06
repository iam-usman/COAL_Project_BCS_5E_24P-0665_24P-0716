; ============================================================================
;  states.inc  -  The game state machine                       (Modules 14 + 15)
;
;  ONE variable, game_state (0..8, the STATE_ constants), drives the program.
;  The main loop in mario.asm is only:        WaitTick -> RunState -> repeat
;  RunState reads the keys and jumps through state_table, a table of nine
;  procedure addresses INDEXED BY THE STATE NUMBER (jump table, manual 5.12).
;
;  Every state has the same three parts:
;     EnterXxx  runs ONCE when the state is entered: sets game_state, resets
;               state_timer and clock_running, draws the first picture.
;     StateXxx  runs once per frame (30 per second) while in that state.
;     exit      is the next state's Enter procedure (nothing special is needed).
;
;  KEY EDGES.  key_state (input.inc) is a LEVEL table: 1 for as long as a key is
;  held. Menus, P, Enter and Esc must react only once per press, so ReadKeys
;  takes a snapshot at the start of every frame: key_prev := key_now,
;  key_now := key_state. KeyPressed(scan) is true only when key_now = 1 and
;  key_prev = 0, i.e. in the ONE frame where the key went from up to down.
;  Because the snapshot is taken once per frame, a key that goes down while the
;  frame is being drawn is seen as an edge in the next frame, never lost, never
;  seen twice. A key still held when a new screen appears has key_prev = 1, so
;  it is NOT a new press (holding Esc cannot fall through PLAYING -> TITLE ->
;  EXIT; a held Enter cannot skip the next screen).
;
;  TIMERS.  state_timer counts frames (ticks) in the current state: 30 = 1 s.
;  The level clock (time_left) is counted by the timer interrupt, and only
;  while clock_running = 1 (PLAYING). Everything else is frame counting.
;
;  Order of the file: key helpers, RunState, TITLE, PLAYING, PAUSED, DYING,
;  LIFE LOST, WIN, COMPLETE, GAME OVER, EXIT, NewGame / StartLevel, debug keys,
;  and the jump table at the end.
; ============================================================================

; JPRESS scancode, label   -> jumps to label if that key was PRESSED this frame
; (edge: down now, up in the previous frame). Changes AL and flags.
%macro JPRESS 2
        push word %1
        call KeyPressed
        test al, al
        jnz  %2
%endmacro


; ----------------------------------------------------------------------------
; ReadKeys
; Purpose : Frame snapshot for the edge detection: key_prev := key_now, then
;           key_now := key_state (two REP MOVSW of 64 words each).
; Inputs  : key_state        Outputs : key_now, key_prev        Changes : flags only
; ----------------------------------------------------------------------------
ReadKeys:
        push cx
        push si
        push di
        push es
        push ds
        pop  es                     ; ES = DS for MOVSW
        cld
        mov  si, key_now
        mov  di, key_prev
        mov  cx, 64                 ; 128 bytes
        rep  movsw
        mov  si, key_state
        mov  di, key_now
        mov  cx, 64
        rep  movsw
        pop  es
        pop  di
        pop  si
        pop  cx
        ret


; ----------------------------------------------------------------------------
; SyncKeys
; Purpose : key_now := key_state and key_prev := key_state. Used at a level
;           start ("clear the previous-key table"): afterwards no key counts
;           as newly pressed, not even one that is still held. (Filling the
;           table with zeros instead would make a held key look like a new
;           press in the next frame.)
; Inputs  : key_state        Outputs : key_now, key_prev        Changes : flags only
; ----------------------------------------------------------------------------
SyncKeys:
        push cx
        push si
        push di
        push es
        push ds
        pop  es
        cld
        mov  si, key_state
        mov  di, key_now
        mov  cx, 64
        rep  movsw
        mov  si, key_state
        mov  di, key_prev
        mov  cx, 64
        rep  movsw
        pop  es
        pop  di
        pop  si
        pop  cx
        ret


; ----------------------------------------------------------------------------
; KeyPressed(scan)
; Purpose : Edge test: was this key pressed in THIS frame (down in key_now,
;           up in key_prev)?
; Inputs  : [bp+4] = scan code (bit 7 ignored)
; Outputs : AL = 1 newly pressed, 0 otherwise        Changes : AL and flags
; ----------------------------------------------------------------------------
KeyPressed:
        push bp
        mov  bp, sp
        push bx
        mov  bx, [bp+4]
        and  bx, 7Fh
        xor  al, al
        cmp  byte [key_now+bx], 0
        je   .done                  ; not held now
        cmp  byte [key_prev+bx], 0
        jne  .done                  ; it was already held: not new
        mov  al, 1
.done:
        pop  bx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; RunState
; Purpose : One frame of the state machine: take the key snapshot, then call
;           the state procedure that state_table holds for game_state. A state
;           number above STATE_EXIT cannot happen; if it ever does the game
;           leaves (safe) instead of jumping into the data.
; Inputs  : game_state        Outputs : whatever the state changes
; Changes : no registers
; ----------------------------------------------------------------------------
RunState:
        pusha
        call ReadKeys
        xor  bx, bx
        mov  bl, [game_state]
        cmp  bl, STATE_EXIT
        ja   .bad
        shl  bx, 1                  ; 2 bytes per table entry
        call word [state_table+bx]  ; the jump table: index = state number
        jmp  .done
.bad:
        mov  byte [game_state], STATE_EXIT
.done:
        popa
        ret


; ============================================================================
;  STATE_TITLE
; ============================================================================

; ----------------------------------------------------------------------------
; EnterTitle
; Purpose : Entry of TITLE (from the program start, Esc while playing or
;           paused, Enter on GAME OVER / LEVEL COMPLETE). Highlight on START
;           GAME, clock off, static picture + menu drawn and shown.
; Inputs  : none        Outputs : game_state, menu_sel        Changes : no registers
; ----------------------------------------------------------------------------
EnterTitle:
        mov  byte [game_state], STATE_TITLE
        mov  byte [clock_running], 0
        mov  byte [menu_sel], 0
        mov  word [state_timer], 0
        call DrawTitleStatic
        call DrawTitleMenu
        call Present
        ret


; ----------------------------------------------------------------------------
; StateTitle
; Purpose : Each frame: Esc -> EXIT; Up -> highlight START GAME; Down ->
;           highlight EXIT; Enter -> NewGame (START GAME) or EXIT. All are
;           edge tests. Then the menu is redrawn and shown.
; Inputs  : key snapshot        Outputs : menu_sel, state changes
; Changes : no registers
; ----------------------------------------------------------------------------
StateTitle:
        pusha
        JPRESS SC_ESC, .leave
        JPRESS SC_UP, .up
        JPRESS SC_DOWN, .down
        JPRESS SC_ENTER, .enter
        jmp  .draw
.up:
        mov  byte [menu_sel], 0
        jmp  .draw
.down:
        mov  byte [menu_sel], 1
        jmp  .draw
.enter:
        cmp  byte [menu_sel], 0
        jne  .leave                 ; EXIT selected
        call NewGame                ; START GAME: score 0, coins 0, lives 3, PLAYING
        jmp  .done
.leave:
        call EnterExit
        jmp  .done
.draw:
        call DrawTitleMenu
        call Present
.done:
        popa
        ret


; ============================================================================
;  STATE_PLAYING
; ============================================================================

; ----------------------------------------------------------------------------
; StatePlaying
; Purpose : One frame of the game in the order of the manual (5.13):
;             1 wait tick (main loop)      2 keys: Esc -> TITLE, P -> PAUSED,
;             3 Mario                         debug keys
;             4 enemies, items             5 Mario against enemies, coins, mushrooms
;             6 invulnerability counter    7 flags: win first, then death
;             8 camera                     9 draw   10 Present
;           Step 7 rule: level_won beats everything (the flag points were
;           already added by CheckFlag, so the level must really be won);
;           otherwise hero_dead (enemy, pit) or time_up start the death.
; Inputs  : key snapshot and all game variables        Outputs : state changes
; Changes : no registers
; ----------------------------------------------------------------------------
StatePlaying:
        pusha
        JPRESS SC_ESC, .to_title
        JPRESS SC_P, .to_pause
        call DebugKeys              ; step 2 (debug keys work only here)
        call UpdateHero             ; step 3
        call UpdateEnemies          ; step 4
        call UpdateItems
        call ResolveEnemies         ; step 5
        call CollectCoins
        call CollectMushrooms
        call CountTimers            ; step 6 (the clock itself is in the timer interrupt)
        call CheckHeroFlags         ; step 7: sets time_up, level_won (+ flag points)
        cmp  byte [level_won], 0
        jne  .win
        cmp  byte [hero_dead], 0
        jne  .die
        cmp  byte [time_up], 0
        jne  .die
        call UpdateCamera           ; step 8
        call DrawWorld              ; step 9
        call DrawHero
        call DrawStatusBar
        call Present                ; step 10
        jmp  .done
.to_title:
        call EnterTitle
        jmp  .done
.to_pause:
        call EnterPaused
        jmp  .done
.win:
        call EnterWin
        jmp  .done
.die:
        call EnterDying
.done:
        popa
        ret


; ============================================================================
;  STATE_PAUSED
; ============================================================================

; ----------------------------------------------------------------------------
; EnterPaused
; Purpose : P was pressed while playing. Freezes the clock and draws the pause
;           box on top of the last playing picture (still in the frame
;           buffer), then shows it once. While paused nothing else is drawn
;           or updated, so the picture, the enemies and hero_invuln stay put.
; Inputs  : none        Outputs : game_state, clock_running        Changes : no registers
; ----------------------------------------------------------------------------
EnterPaused:
        mov  byte [game_state], STATE_PAUSED
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        call DrawPauseBox
        call Present
        ret


; ----------------------------------------------------------------------------
; StatePaused
; Purpose : P (edge) -> back to PLAYING with the clock running again (no reset:
;           the next playing frame simply redraws the world over the box);
;           Esc (edge) -> TITLE.
; Inputs  : key snapshot        Outputs : state changes        Changes : no registers
; ----------------------------------------------------------------------------
StatePaused:
        pusha
        JPRESS SC_P, .resume
        JPRESS SC_ESC, .to_title
        jmp  .done
.resume:
        mov  byte [game_state], STATE_PLAYING
        mov  byte [clock_running], 1
        jmp  .done
.to_title:
        call EnterTitle
.done:
        popa
        ret


; ============================================================================
;  STATE_DYING
; ============================================================================

; ----------------------------------------------------------------------------
; EnterDying
; Purpose : Mario died (enemy as Small, pit at any health, clock 0 at any
;           health). Freezes the clock (enemies and keys are frozen because
;           StateDying does not update them). Sets up the animation:
;             death_y / death_yf = feet position (signed whole pixels + fraction)
;             death_vy           = DEATH_HOP_VEL (hop up ~48 px), or for a pit
;                                  death the current fall speed (no hop)
;           A pit death is recognised by the top of the body being at or below
;           PIT_Y (the same rule as HeroPitCheck), measured BEFORE hero_hp is
;           set to 1: the animation always shows the small jumping Mario.
;           hero_invuln := 0 so he does not blink.
; Inputs  : hero variables        Outputs : death_*, game_state        Changes : no registers
; ----------------------------------------------------------------------------
EnterDying:
        pusha
        mov  byte [game_state], STATE_DYING
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        mov  byte [hero_dead], 1
        mov  word [hero_invuln], 0
        call HeroFeetPx             ; AX = feet (whole pixels)
        mov  bx, ax
        call HeroHeight             ; AX = body height (16 or 32)
        sub  bx, ax                 ; BX = top of the body
        mov  byte [death_pit], 0
        cmp  bx, PIT_Y
        jl   .not_pit               ; signed compare: the top may be negative
        mov  byte [death_pit], 1
.not_pit:
        mov  al, [hero_feet_y]      ; fraction byte of the feet
        mov  [death_yf], al
        call HeroFeetPx
        mov  [death_y], ax
        cmp  byte [death_pit], 0
        jne  .pit
        mov  word [death_vy], DEATH_HOP_VEL
        jmp  .small
.pit:
        mov  ax, [hero_vy]          ; pit: just keep falling (never rising)
        test ax, ax
        jns  .keep
        xor  ax, ax
.keep:
        mov  [death_vy], ax
.small:
        mov  byte [hero_hp], 1      ; the animation (and the new life) is Small
        popa
        ret


; ----------------------------------------------------------------------------
; StateDying
; Purpose : One frame of the death animation, NO collisions:
;             position := position + speed   (16.8: add the fraction byte, then
;                                              ADC the whole pixels)
;             speed    := speed + DEATH_GRAVITY (at most DEATH_MAX_FALL)
;           The frozen level, Mario (spr_hero_jump) and the HUD are drawn.
;           Finished when state_timer >= DEATH_TICKS (1.5 s) AND Mario's top is
;           at or below PIT_Y (he has left the screen), or after
;           DEATH_MAX_TICKS in any case. Then lives := lives - 1 and the next
;           state is LIFE LOST (lives left) or GAME OVER (none).
;           death_y is kept at 240 at most (the 8.8 feet of the hero could
;           not hold more) so a falling Mario can never wrap around.
; Inputs  : death_*, state_timer        Outputs : state changes        Changes : no registers
; ----------------------------------------------------------------------------
StateDying:
        pusha
        inc  word [state_timer]
        mov  ax, [death_vy]
        add  [death_yf], al         ; fraction part first ...
        mov  al, ah
        cbw                         ; AX = whole pixels of the speed, sign extended
        adc  [death_y], ax          ; ... then the whole pixels plus the carry
        mov  ax, [death_vy]
        add  ax, DEATH_GRAVITY
        cmp  ax, DEATH_MAX_FALL
        jle  .speed_ok              ; signed: rising speeds are negative
        mov  ax, DEATH_MAX_FALL
.speed_ok:
        mov  [death_vy], ax
        cmp  word [death_y], 240
        jle  .pos_ok
        mov  word [death_y], 240    ; far below the screen: stop there
.pos_ok:
        mov  ax, [state_timer]
        cmp  ax, DEATH_MAX_TICKS
        jae  .finished              ; safety: the animation always ends
        cmp  ax, DEATH_TICKS
        jb   .draw                  ; at least 1.5 s
        mov  ax, [death_y]
        sub  ax, TILE_SIZE          ; top of the small body
        cmp  ax, PIT_Y
        jl   .draw                  ; signed: still visible
.finished:
        cmp  byte [lives], 0
        je   .no_lives
        dec  byte [lives]           ; manual 5.8 step 3
.no_lives:
        cmp  byte [lives], 0
        je   .over
        call EnterLifeLost
        jmp  .done
.over:
        call EnterGameOver
        jmp  .done
.draw:
        call DrawWorld              ; frozen level (enemies are not updated)
        mov  ax, [hero_x]
        sub  ax, [camera_x]         ; screen x
        mov  bx, [death_y]
        sub  bx, TILE_SIZE          ; top of the sprite (may be above the screen)
        xor  dx, dx
        cmp  byte [hero_facing], 0
        je   .pose
        or   dl, SPR_MIRROR
.pose:
        push ax
        push bx
        push word spr_hero_jump     ; the jumping pose
        push dx
        call DrawSprite
        call DrawStatusBar
        call Present
.done:
        popa
        ret


; ============================================================================
;  STATE_LIFELOST
; ============================================================================

; ----------------------------------------------------------------------------
; EnterLifeLost
; Purpose : Draws the "WORLD 1-1 / Mario x lives / LIVES LEFT" screen once.
; Inputs  : lives        Outputs : game_state        Changes : no registers
; ----------------------------------------------------------------------------
EnterLifeLost:
        mov  byte [game_state], STATE_LIFELOST
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        call DrawLifeLostScreen
        call Present
        ret


; ----------------------------------------------------------------------------
; StateLifeLost
; Purpose : Waits LIFELOST_TICKS (60 = 2 s), then StartLevel (level reset and
;           PLAYING). Keys are ignored.
; Inputs  : state_timer        Outputs : state change        Changes : no registers
; ----------------------------------------------------------------------------
StateLifeLost:
        inc  word [state_timer]
        cmp  word [state_timer], LIFELOST_TICKS
        jb   .done
        call StartLevel
.done:
        ret


; ============================================================================
;  STATE_WIN
; ============================================================================

; ----------------------------------------------------------------------------
; EnterWin
; Purpose : The pole was touched (level_won = 1, flag points ALREADY added once
;           by CheckFlag - nothing is added here). Freezes the clock, ignores
;           the keys (StateWin does not read them) and snaps Mario to the pole:
;           hero_x := WIN_POLE_X, speeds 0, facing right, jumping pose, no
;           blinking, hero_dead cleared (a simultaneous hit does not matter).
;           Feet are limited to the foot of the pole.
; Inputs  : hero variables        Outputs : game_state, win_phase        Changes : no registers
; ----------------------------------------------------------------------------
EnterWin:
        mov  byte [game_state], STATE_WIN
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        mov  byte [win_phase], 0
        mov  word [hero_x], WIN_POLE_X
        mov  byte [hero_xf], 0
        mov  word [hero_vx], 0
        mov  word [hero_vy], 0
        mov  byte [hero_on_ground], 0       ; Small Mario shows the jumping pose
        mov  byte [hero_facing], 0
        mov  word [hero_invuln], 0
        mov  byte [hero_dead], 0
        mov  byte [hero_anim], 0
        cmp  word [hero_feet_y], WIN_BASE_FEET << 8
        jbe  .feet_ok                       ; 8.8 unsigned compare
        mov  word [hero_feet_y], WIN_BASE_FEET << 8
.feet_ok:
        ret


; ----------------------------------------------------------------------------
; StateWin
; Purpose : Phase 0: Mario slides down the pole, WIN_SLIDE_SPEED per tick,
;           until his feet reach WIN_BASE_FEET. Phase 1 (state_timer counts
;           from 0 again): for WIN_WALK_TICKS he walks right 1 pixel per tick,
;           then he is not drawn any more ("disappears into the castle") until
;           WIN_END_TICKS (30 = 1 s) have passed -> LEVEL COMPLETE.
;           The frozen level and the HUD are drawn every frame.
; Inputs  : win_phase, state_timer, hero variables        Outputs : state change
; Changes : no registers
; ----------------------------------------------------------------------------
StateWin:
        pusha
        inc  word [state_timer]
        cmp  byte [win_phase], 0
        jne  .phase1
        mov  ax, [hero_feet_y]              ; phase 0: slide (feet are 8.8 unsigned)
        add  ax, WIN_SLIDE_SPEED
        cmp  ax, WIN_BASE_FEET << 8
        jb   .slide_store
        mov  ax, WIN_BASE_FEET << 8         ; arrived at the foot of the pole
        mov  byte [win_phase], 1
        mov  word [state_timer], 0
        mov  byte [hero_on_ground], 1       ; now he stands: walking pictures
.slide_store:
        mov  [hero_feet_y], ax
        jmp  .draw
.phase1:
        cmp  word [state_timer], WIN_END_TICKS
        jae  .finished
        cmp  word [state_timer], WIN_WALK_TICKS
        ja   .draw                          ; already gone: just wait
        inc  word [hero_x]                  ; walk right, 1 pixel per tick
        mov  word [hero_vx], 0100h          ; "moving": DrawHero picks the walk pictures
        inc  byte [hero_anim]
.draw:
        call DrawWorld
        cmp  byte [win_phase], 0
        je   .show
        cmp  word [state_timer], WIN_WALK_TICKS
        ja   .hidden                        ; disappeared
.show:
        call DrawHero
.hidden:
        call DrawStatusBar
        call Present
        jmp  .done
.finished:
        call EnterComplete
.done:
        popa
        ret


; ============================================================================
;  STATE_COMPLETE
; ============================================================================

; ----------------------------------------------------------------------------
; EnterComplete
; Purpose : Enters LEVEL COMPLETE. ONCE (this procedure runs once per level):
;             score_before := score (it already holds the flag points)
;             time_bonus   := time_left * TIME_BONUS_PER_SEC (max 300 * 50)
;             AddScore(time_bonus, 0)  -> 32-bit add with the clamp at 999,999
;           Then the screen is drawn (it shows score_before, the bonus and the
;           new score) and presented. No life is given for completing a level.
; Inputs  : score, time_left        Outputs : score, score_before, time_bonus
; Changes : no registers
; ----------------------------------------------------------------------------
EnterComplete:
        pusha
        mov  byte [game_state], STATE_COMPLETE
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        mov  ax, [score]
        mov  [score_before], ax
        mov  ax, [score+2]
        mov  [score_before+2], ax
        mov  ax, [time_left]
        mov  bx, TIME_BONUS_PER_SEC
        mul  bx                             ; DX:AX = time_left * 50 (DX = 0, 300*50 = 15000)
        mov  [time_bonus], ax
        push ax                             ; AddScore(low, high)
        push word 0
        call AddScore
        call DrawCompleteScreen
        call Present
        popa
        ret


; ----------------------------------------------------------------------------
; StateComplete
; Purpose : Enter (edge) -> TITLE. (A new game starts from scratch from there.)
; Inputs  : key snapshot        Outputs : state change        Changes : no registers
; ----------------------------------------------------------------------------
StateComplete:
        pusha
        JPRESS SC_ENTER, .go
        jmp  .done
.go:
        call EnterTitle
.done:
        popa
        ret


; ============================================================================
;  STATE_GAMEOVER
; ============================================================================

; ----------------------------------------------------------------------------
; EnterGameOver
; Purpose : Last life lost: draws the GAME OVER screen once (final score,
;           coins, time left on the clock when Mario died).
; Inputs  : score, coins, time_left        Outputs : game_state        Changes : no registers
; ----------------------------------------------------------------------------
EnterGameOver:
        mov  byte [game_state], STATE_GAMEOVER
        mov  byte [clock_running], 0
        mov  word [state_timer], 0
        call DrawGameOverScreen
        call Present
        ret


; ----------------------------------------------------------------------------
; StateGameOver
; Purpose : Enter (edge) -> TITLE.
; Inputs  : key snapshot        Outputs : state change        Changes : no registers
; ----------------------------------------------------------------------------
StateGameOver:
        pusha
        JPRESS SC_ENTER, .go
        jmp  .done
.go:
        call EnterTitle
.done:
        popa
        ret


; ============================================================================
;  STATE_EXIT
; ============================================================================

; ----------------------------------------------------------------------------
; EnterExit
; Purpose : Leaving the game (Enter on EXIT or Esc at the title). Only sets the
;           state; the main loop sees STATE_EXIT and jumps to ExitToDos, the
;           ONE place that gives back keyboard, timer, PIT rate, frame buffer
;           and the text mode.
; Inputs  : none        Outputs : game_state        Changes : no registers
; ----------------------------------------------------------------------------
EnterExit:
        mov  byte [game_state], STATE_EXIT
        mov  byte [clock_running], 0
        ret


; ----------------------------------------------------------------------------
; StateExit
; Purpose : The ninth entry of the jump table. The main loop never calls it
;           (it leaves as soon as game_state = STATE_EXIT); it only keeps the
;           table complete (9 entries, one per state).
; Inputs  : none        Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
StateExit:
        ret


; ============================================================================
;  Starting a game / a level   (Module 15)
; ============================================================================

; ----------------------------------------------------------------------------
; NewGame
; Purpose : New game (START GAME): score 0, coins 0, lives START_LIVES (3),
;           then StartLevel (everything else, and the state PLAYING).
; Inputs  : none        Outputs : score, coins, lives and see StartLevel
; Changes : no registers
; ----------------------------------------------------------------------------
NewGame:
        mov  word [score], 0
        mov  word [score+2], 0
        mov  byte [coins], 0
        mov  byte [lives], START_LIVES
        call StartLevel
        ret


; ----------------------------------------------------------------------------
; StartLevel
; Purpose : The ONE procedure that puts the level in its start condition. It is
;           used by a new game AND by the restart after a lost life, so the
;           two can never differ (score, coins and lives are not touched):
;             map           map_work := map_orig (ResetMap): blocks, bricks, coins back
;             enemies       InitEnemies; items, bumps, coin pops: InitItems
;             Mario         InitHero: x = 32, feet on row 9, Small, still, facing
;                           right, on_ground 0, stomp chain 0, invulnerability 0,
;                           hero_dead 0; the SPACE lock is set if SPACE is held,
;                           so a held key does not jump at once
;             camera        InitCamera: 0
;             clock         time_left = 300, second_ticks = 0
;             flags         level_won, time_up, flag_row, stomp_ok, win_phase 0
;             animation     enemy_anim 0, state_timer 0
;             keys          SyncKeys (no phantom edges)
;           Last it sets game_state = PLAYING and clock_running = 1. The clock is
;           stopped while the variables are written so the interrupt cannot
;           change them half way.
; Inputs  : none        Outputs : see above        Changes : no registers
; ----------------------------------------------------------------------------
StartLevel:
        pusha
        mov  byte [clock_running], 0
        call ResetMap
        call InitHero
        call InitCamera
        call InitEnemies
        call InitItems
        mov  word [time_left], LEVEL_TIME
        mov  byte [second_ticks], 0
        mov  byte [level_won], 0
        mov  byte [time_up], 0
        mov  byte [flag_row], 0
        mov  byte [stomp_ok], 0
        mov  byte [enemy_anim], 0
        mov  byte [win_phase], 0
        mov  byte [death_pit], 0
        mov  word [state_timer], 0
        call SyncKeys
        push word SC_SPACE
        call IsKeyDown
        test al, al
        jz   .space_up
        mov  byte [hero_jump_lock], 1       ; SPACE is held: no automatic jump
.space_up:
        mov  byte [game_state], STATE_PLAYING
        mov  byte [clock_running], 1
        popa
        ret


; ----------------------------------------------------------------------------
; DebugKeys   (called by StatePlaying only; listed in the README)
; Purpose : C  +99 coins (the next coin gives +1 life and the counter restarts)
;           T  time_left := 5
;           S  score + 100,000 (tests the clamp at 999,999)
;           F  Mario to column 56 in the air (x = 896, feet y = 48): hold RIGHT
;              to hit the top of the pole (5000), or let him land and jump at
;              it from the ground (100)
;           Each key acts once per press (edge).
; Inputs  : key snapshot        Outputs : coins, lives, time_left, score, hero_*
; Changes : no registers
; ----------------------------------------------------------------------------
DebugKeys:
        pusha
        push word SC_C
        call KeyPressed
        test al, al
        jz   .not_c
        mov  cx, 99
.coin_loop:
        call AddCoin                ; the 100th coin gives the life inside AddCoin
        dec  cx
        jnz  .coin_loop
.not_c:
        push word SC_T
        call KeyPressed
        test al, al
        jz   .not_t
        mov  word [time_left], 5
.not_t:
        push word SC_S
        call KeyPressed
        test al, al
        jz   .not_s
        push word 86A0h             ; 100,000 = 0001 86A0h
        push word 1
        call AddScore
.not_s:
        push word SC_F
        call KeyPressed
        test al, al
        jz   .done
        mov  word [hero_x], 56*TILE_SIZE
        mov  byte [hero_xf], 0
        mov  word [hero_feet_y], (3*TILE_SIZE) << 8
        mov  word [hero_vx], 0
        mov  word [hero_vy], 0
.done:
        popa
        ret


; ---- the jump table: ONE entry per state, in the order of the STATE_ constants ----
state_table     dw StateTitle           ; STATE_TITLE    = 0
                dw StatePlaying         ; STATE_PLAYING  = 1
                dw StatePaused          ; STATE_PAUSED   = 2
                dw StateDying           ; STATE_DYING    = 3
                dw StateLifeLost        ; STATE_LIFELOST = 4
                dw StateWin             ; STATE_WIN      = 5
                dw StateComplete        ; STATE_COMPLETE = 6
                dw StateGameOver        ; STATE_GAMEOVER = 7
                dw StateExit            ; STATE_EXIT     = 8
