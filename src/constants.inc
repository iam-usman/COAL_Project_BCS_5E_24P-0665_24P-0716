; ============================================================================
;  constants.inc  -  Named constants and macros                    (Module 1)
;  Super Mario Engine - EL2003 COAL semester project
;
;  Nothing in this file produces code or data; it only gives names to numbers
;  so the rest of the program reads like English.
; ============================================================================

; ------------------------------------------------------------------ display --
VIDEO_SEG       equ 0A000h          ; VGA Mode 13h video memory segment
SCREEN_W        equ 320             ; screen width in pixels
SCREEN_H        equ 200             ; screen height in pixels
VIEW_H          equ 192             ; playfield height (12 rows x 16 px);
                                    ; the bottom 8 pixel rows stay black
TILE_SIZE       equ 16              ; tile / small sprite size in pixels
VIEW_COLS       equ 20              ; tile columns visible on the screen
FB_PARAS        equ 4000            ; frame buffer size in paragraphs (64,000 B)
FB_WORDS        equ 32000           ; frame buffer size in words (REP STOSW/MOVSW)

; ------------------------------------------------------------------- level --
MAP_COLS        equ 60              ; level width in tiles
MAP_ROWS        equ 12              ; level height in tiles (row 0 = HUD strip)
MAP_SIZE        equ MAP_COLS*MAP_ROWS               ; 720 bytes per map copy
LEVEL_W_PX      equ MAP_COLS*TILE_SIZE              ; 960 pixels
CAM_MAX         equ LEVEL_W_PX-SCREEN_W             ; 640 = last camera position
PIT_Y           equ 192             ; top of Mario at/below this y = fell in a pit
TILE_ART_BYTES  equ 12*TILE_SIZE*TILE_SIZE          ; 12 bitmaps x 256 bytes

; Tile codes (Appendix A.2)
TILE_SKY        equ 0
TILE_GROUND     equ 1
TILE_BRICK      equ 2
TILE_Q_COIN     equ 3               ; "?" block holding a coin
TILE_Q_MUSH     equ 4               ; "?" block holding a mushroom
TILE_EMPTY      equ 5               ; used-up block
TILE_PIPE_TL    equ 6               ; pipe top-left
TILE_PIPE_TR    equ 7               ; pipe top-right
TILE_PIPE_BL    equ 8               ; pipe body-left
TILE_PIPE_BR    equ 9               ; pipe body-right
TILE_STAIR      equ 10
TILE_COIN       equ 11              ; not solid: collected on overlap
TILE_FLAG       equ 12              ; not solid: touching it wins the level

; ----------------------------------------------------------------- colours --
; Palette indexes. The palette itself is in data.inc (we program our own).
C_BLACK         equ 0               ; also "transparent" inside sprites
C_SKY           equ 1
C_GREEN         equ 2
C_BRICK         equ 3               ; brick and dirt orange
C_LGREEN        equ 4
C_DGREEN        equ 5
C_QBLOCK        equ 6               ; "?" block orange
C_YELLOW        equ 7
C_RED           equ 8
C_SKIN          equ 9
C_BROWN         equ 10
C_WHITE         equ 11
C_TAN           equ 12
C_BLUE          equ 13
C_DBROWN        equ 14
C_OUTLINE       equ 15              ; real black used for outlines

; ------------------------------------------------------------- scan codes ---
; Keyboard scan codes (Appendix A.3). Release = code OR 80h.
SC_ESC          equ 01h
SC_P            equ 19h
SC_ENTER        equ 1Ch
SC_LSHIFT       equ 2Ah
SC_SPACE        equ 39h
SC_LEFT         equ 4Bh
SC_RIGHT        equ 4Dh
SC_UP           equ 48h
SC_DOWN         equ 50h
; Extra keys used only by the Module 3 test harness
SC_R            equ 13h
SC_M            equ 32h

; ------------------------------------------------------------- game limits --
START_LIVES     equ 3
MAX_LIVES       equ 99
LEVEL_TIME      equ 300
MAX_ENEMIES     equ 8
ENEMY_SIZE      equ 12              ; bytes per enemy record (see SPEC.md)
INVULN_TICKS    equ 60              ; about 2 seconds at 30 frames per second

; ------------------------------------------------------------- game states --
STATE_TITLE     equ 0
STATE_PLAYING   equ 1
STATE_PAUSED    equ 2
STATE_DYING     equ 3
STATE_LIFELOST  equ 4
STATE_WIN       equ 5
STATE_COMPLETE  equ 6
STATE_GAMEOVER  equ 7
STATE_EXIT      equ 8

; ------------------------------------------------- physics (8.8 fixed point) --
; High byte = whole pixels, low byte = fraction. Negative = two's complement.
WALK_ACCEL      equ 0020h           ; 0.125 px/frame^2
FRICTION        equ 0010h           ; 0.0625
MAX_WALK        equ 0180h           ; 1.5 px/frame
MAX_RUN         equ 0280h           ; 2.5
GRAVITY         equ 0040h           ; 0.25
JUMP_VEL        equ 0FA80h          ; -5.5
JUMP_CUT        equ 0FE00h          ; -2.0
MAX_FALL        equ 0400h           ; 4.0
STOMP_BOUNCE    equ 0FD00h          ; -3.0
GOOMBA_SPD      equ 0080h           ; 0.5
KOOPA_SPD       equ 00C0h           ; 0.75
SHELL_SPD       equ 0300h           ; 3.0
MUSH_SPD        equ 0100h           ; 1.0

; ------------------------------------------------------------------ macros --
; PUTPIXEL x, y, colour          -> calls PutPixel with the three stack inputs
%macro PUTPIXEL 3
        push word %1
        push word %2
        push word %3
        call PutPixel
%endmacro

; FILLRECT x, y, w, h, colour    -> calls FillRect with the five stack inputs
%macro FILLRECT 5
        push word %1
        push word %2
        push word %3
        push word %4
        push word %5
        call FillRect
%endmacro

; ---- ADD THESE LINES TO constants.inc (Modules 11-13) ----
; Enemy / item record field offsets (12-byte record, SPEC section 6)
EN_TYPE         equ 0               ; byte: see ET_* (items: IT_*)
EN_STATE        equ 1               ; byte: see ES_* (bump item: tile code to draw)
EN_X            equ 2               ; word: world x, whole pixels (signed)
EN_Y            equ 4               ; word: 8.8 top edge (high byte = pixel row)
EN_VX           equ 6               ; word: 8.8 signed
EN_VY           equ 8               ; word: 8.8 signed
EN_TIMER        equ 10              ; byte: flat time / shell grace frames / animation frames
EN_XF           equ 11              ; byte: fraction of x
; Enemy types and states
ET_NONE         equ 0
ET_GOOMBA       equ 1
ET_KOOPA        equ 2
ET_SHELL        equ 3
ES_INACTIVE     equ 0
ES_WALK         equ 1
ES_FLAT         equ 2
ES_SHELL_STILL  equ 3
ES_SHELL_SLIDE  equ 4
ENEMY_FLAT_TICKS equ 30             ; squashed Goomba stays 30 ticks (1 s)
SHELL_GRACE     equ 8               ; frames a kicked / new shell ignores Mario
ACTIVATE_DIST   equ 16              ; wakes up when screen_x < 320 + 16 (one tile)
DESPAWN_LEFT    equ 32              ; removed when more than 32 px left of the camera
ENEMY_HB_X      equ 2               ; enemy hitbox: 2 px in from the left ...
ENEMY_HB_Y      equ 2               ; ... 2 px down from the top ...
ENEMY_HB_W      equ 12              ; ... 12 wide
ENEMY_HB_H      equ 14              ; ... and 14 high (stomp middle = y + 2 + 7)
STOMP_BOUNCE_HIGH equ 0FC00h        ; -4.0: stomp bounce while SPACE is held (my choice)
; Points and coins
SCORE_COIN      equ 200
SCORE_BRICK     equ 50
SCORE_KICK      equ 400
SCORE_SHELLKILL equ 500
SCORE_MUSH      equ 1000
COINS_FOR_LIFE  equ 100
; Items
MAX_ITEMS       equ 8
IT_NONE         equ 0
IT_MUSH         equ 1
IT_COINPOP      equ 2
IT_BUMP         equ 3
COIN_POP_FRAMES equ 12              ; the coin rises for 12 frames ...
COIN_POP_SPEED  equ 4               ; ... 4 pixels per frame (my choice)
BUMP_FRAMES     equ 6               ; bump animation length (my choice)

; ---- ADD THESE LINES TO constants.inc (Modules 14-15) ----
; Debug keys (PLAYING only; listed in the README)
SC_C            equ 2Eh             ; C : add 99 coins (the next coin gives +1 life)
SC_T            equ 14h             ; T : time_left := 5 (clock runs out in 5 seconds)
SC_S            equ 1Fh             ; S : score + 100,000 (tests the 999,999 clamp)
SC_F            equ 21h             ; F : move Mario to the flag area (in the air, column 54)
; Tick timers: one tick = one frame = 1/30 s. All values are "your choice" values unless the manual gives them.
LIFELOST_TICKS  equ 60              ; life-lost screen: 2 s (manual 5.8)
DEATH_TICKS     equ 45              ; death animation: at least 45 ticks = 1.5 s (manual 5.8)
DEATH_MAX_TICKS equ 150             ; safety limit: the animation always ends (my choice)
DEATH_HOP_VEL   equ 0FAB0h          ; 8.8: -5.3125 px/tick, rises about 48 px with DEATH_GRAVITY (my choice)
DEATH_GRAVITY   equ 0050h           ; 8.8: 0.3125 px/tick^2, a little stronger than the game gravity (my choice)
DEATH_MAX_FALL  equ 0600h           ; 8.8: 6.0 px/tick, top fall speed while dying (my choice)
WIN_POLE_X      equ 57*TILE_SIZE-6  ; hero_x on the pole: his hands overlap the pole column (my choice)
WIN_BASE_FEET   equ 9*TILE_SIZE     ; feet y at the foot of the pole = top of the base block (row 9)
WIN_SLIDE_SPEED equ 0380h           ; 8.8: 3.5 px/tick: from the top of the pole about 1 s (30 ticks)
WIN_WALK_TICKS  equ 12              ; Mario walks 12 px to the right ...
WIN_END_TICKS   equ 30              ; ... and is gone; the walk/disappear part lasts 30 ticks = 1 s
TIME_BONUS_PER_SEC equ 50           ; level complete: bonus = time_left * 50 (manual 5.11)
