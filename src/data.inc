; ============================================================================
;  data.inc  -  All variables and tables, grouped by purpose        (Module 1)
;
;  Everything lives in the single .COM segment. The 64,000-byte frame buffer
;  is NOT here: it is a second segment allocated at start (see AllocFrameBuffer).
; ============================================================================

; ---- memory / video ----------------------------------------------------------
fb_seg          dw 0                ; segment of the off-screen frame buffer

; ---- camera ------------------------------------------------------------------
camera_x        dw 0                ; world x of the left screen edge (whole pixels)

; ---- hero (Module 9) -----------------------------------------------------------
hero_x          dw 0                ; world x of the sprite's left edge, WHOLE pixels (signed); fraction in hero_xf
hero_feet_y     dw 0                ; 8.8 y of the row just below Mario's feet
hero_vx         dw 0                ; 8.8 horizontal speed (signed)
hero_vy         dw 0                ; 8.8 vertical speed (signed, down = positive)
hero_hp         db 1                ; health: 1 = Small, 2 = Super
hero_on_ground  db 0                ; 1 while standing on a solid tile
hero_facing     db 0                ; 0 = right, 1 = left (mirror the sprite)
hero_stomp_chain db 0               ; consecutive stomps since last landing
hero_invuln     dw 0                ; invulnerability ticks left (blink while > 0)
hero_xf         db 0                ; fraction of hero_x (1/256 pixel): x is 16.8 fixed point
hero_dead       db 0                ; 1 = fell into a pit (death sequence = Module 15)
hero_jump_lock  db 0                ; 1 = SPACE held since the last jump started (no auto re-jump)
hero_anim       db 0                ; ticks spent walking on the ground (walk animation clock)

; ---- score, coins, lives -----------------------------------------------------------
score           dd 0                ; 32-bit score (ADD/ADC), clamp at 999,999
coins           db 0                ; 0..99, at 100 -> +1 life
lives           db START_LIVES

; ---- clock (Module 8) -----------------------------------------------------------
tick_count      dw 0                ; incremented by the timer interrupt
tick_seen       dw 0                ; value the game loop has already handled
second_ticks    db 0                ; ticks counted towards the next second
time_left       dw LEVEL_TIME       ; seconds left on the level clock

; ---- game state ------------------------------------------------------------------
game_state      db STATE_TITLE

; ---- keys (Module 7) -----------------------------------------------------------
key_state       times 128 db 0      ; 1 = key held, indexed by scan code
dbg_h_held      db 0                ; test code only: 1 while the H key is held (edge detection)

; ---- enemies (Module 11) --------------------------------------------------------
enemy_table     times MAX_ENEMIES*ENEMY_SIZE db 0

; ---- text -------------------------------------------------------------------------
msg_nomem       db "Not enough memory for the frame buffer.", 13, 10, "$"
msg_test_colours db "MODULE 2 TEST: 16 COLOURS - PRESS A KEY", 0
msg_map_help    db "ARROWS:SCROLL M:MODIFY R:RESET ESC:QUIT", 0

; ---- palette (6-bit R, G, B per colour, indexes 0..15) ----------------------------
palette:
        db  0,  0,  0
        db 23, 37, 63
        db  0, 42,  0
        db 50, 19,  3
        db 36, 56, 16
        db  0, 23,  0
        db 63, 40, 17
        db 63, 54,  0
        db 54, 10,  0
        db 63, 47, 31
        db 34, 17,  0
        db 63, 63, 63
        db 50, 37, 21
        db  0, 22, 62
        db 23,  9,  0
        db  0,  0,  0

; ---- working copy of the level map (changed by gameplay, restored by ResetMap) --------
map_work        times MAP_SIZE db 0

; ---- ADD THESE LINES TO THE END OF THE VARIABLES IN data.inc (Modules 11-13) ----
hero_prev_feet_y dw 0               ; feet (8.8) at the START of this hero tick; written in UpdateHero
level_won       db 0                ; 1 = flag pole touched (win sequence = Module 15)
time_up         db 0                ; 1 = time_left reached 0 (death sequence = Module 15)
flag_row        db 0                ; map row of Mario's bottom edge when he touched the pole
stomp_ok        db 0                ; ResolveEnemies: 1 = Mario was moving down at its start
enemy_anim      db 0                ; frame counter for the walk animation (bit 3 swaps a/b)
dbg_c_held      db 0                ; debug key C already handled for this press
dbg_s_held      db 0                ; debug key S already handled for this press
item_table      times MAX_ITEMS*ENEMY_SIZE db 0   ; mushrooms, coin pops, bumps (same record layout as enemies)

; ---- ADD THESE LINES TO THE END OF THE VARIABLES IN data.inc (Modules 14-15) ----
clock_running   db 0                ; 1 = the timer interrupt may count seconds (only while PLAYING)
state_timer     dw 0                ; ticks (frames) spent in the current state, set to 0 on entry
menu_sel        db 0                ; title menu highlight: 0 = START GAME, 1 = EXIT
win_phase       db 0                ; win sequence: 0 = sliding down the pole, 1 = walking / gone
death_y         dw 0                ; dying Mario: y of the feet, WHOLE pixels, signed (may go above the screen)
death_yf        db 0                ; fraction of death_y (1/256 pixel)
death_vy        dw 0                ; dying Mario: vertical speed, 8.8 signed
death_pit       db 0                ; 1 = this death was a fall into a pit (no upward hop)
key_now         times 128 db 0      ; snapshot of key_state taken once at the start of this frame
key_prev        times 128 db 0      ; the snapshot of the frame before (edge detection)
score_before    dd 0                ; level complete: score before the time bonus (shown as SCORE)
time_bonus      dw 0                ; level complete: time_left * 50 (shown as TIME BONUS)
