; ============================================================================
;  mario.asm  -  SUPER MARIO ENGINE   (EL2003 COAL semester project)
;
;  Build :  nasm -f bin -I src/ src/mario.asm -o MARIO.COM      (see build.bat)
;  Run   :  inside DOSBox (set cycles=max in the [cpu] section of dosbox.conf)
;
;  .COM format: ONE 64 KB segment holds code, data and stack; execution starts
;  at offset 100h. Code comes first, then the include files with procedures,
;  and the data at the very end.
;
;  Module 1 : this file + constants.inc + data.inc   (skeleton, clean exit)
;  Module 2 : video.inc                              (mode 13h, colours, pixels)
;  Module 3 : map.inc + level.inc + art.inc          (level map, tile drawing)
;  Module 5 : video.inc                              (frame buffer, block ops)
;  Module 4 : sprites.inc                            (DrawSprite, sprite art)
;  Module 7 : input.inc                              (keyboard interrupt)
;  Module 8 : timer.inc                              (timer interrupt, WaitTick)
;  Module 6 : camera.inc                             (scrolling camera)
;  Module 9 : hero.inc                               (Mario's movement, drawing)
;  Module 10: collision.inc                          (tiles, RectOverlap)
;  Module 11: bodies.inc + enemies.inc + combat.inc             (Goomba, Koopa, shells, stomp/hurt/kick)
;  Module 12: blocks.inc + items.inc                 (blocks, coins, mushroom, flag pole)
;  Module 13: hud.inc + font.inc + rules.inc         (score, font, HUD, health rules)
;  Module 14: screens.inc + states.inc               (state machine, jump table, all screens)
;  Module 15: states.inc + this file                 (StartLevel / NewGame, death, win, restart, exit)
; ============================================================================

        bits 16
        org  100h

%include "constants.inc"


; ----------------------------------------------------------------------------
; start - program entry point
; Purpose : get memory, prepare the data, enter graphics mode, run the program
;           and leave through ExitToDos. All exits go through ExitToDos so that
;           the keyboard and timer vectors are restored in ONE place.
; ----------------------------------------------------------------------------
start:
        cld
        call AllocFrameBuffer       ; shrink our block, allocate the frame buffer
        jc   no_memory

        push word tile_art          ; turn the readable art text into palette numbers
        push word TILE_ART_BYTES
        call DecodeHex
        push word map_orig          ; ... and the level text into tile codes
        push word MAP_SIZE
        call DecodeHex
        push word sprite_art        ; sprite art text -> palette numbers
        push word SPRITE_ART_BYTES
        call DecodeHex
        call ResetMap               ; working map := original map

        call SetVideoMode13
        call SetPalette
        call InstallKeyboard        ; our INT 09h handler (key_state table)
        call InstallTimer           ; our INT 08h handler: 30 ticks per second
        call EnterTitle             ; game_state = TITLE, first picture on the screen

        ; ---- the whole program: wait for the next tick, run one frame of the current state ----
.main:
        call WaitTick               ; 30 per second
        call RunState               ; reads the keys, jumps through state_table
        cmp  byte [game_state], STATE_EXIT
        jne  .main                  ; Enter on EXIT or Esc on the title sets STATE_EXIT

        jmp  ExitToDos              ; the ONE exit: vectors, PIT rate, text mode, memory

no_memory:
        mov  dx, msg_nomem
        mov  ah, 09h                ; DOS: print '$'-terminated string
        int  21h
        mov  ax, 4C01h              ; exit with error code 1
        int  21h


; ----------------------------------------------------------------------------
; ExitToDos
; Purpose : Single clean exit. Gives the keyboard (INT 09h) and the timer
;           (INT 08h, PIT divisor) back to DOS, restores text mode, frees the
;           frame buffer and returns to DOS. RemoveKeyboard and RemoveTimer
;           are safe to call even if they were never installed.
; ----------------------------------------------------------------------------
ExitToDos:
        call RemoveKeyboard         ; give INT 09h back to the BIOS (Module 7)
        call RemoveTimer            ; give INT 08h and the 18.2 Hz rate back (Module 8)
        call SetTextMode
        call FreeFrameBuffer
        mov  ax, 4C00h              ; DOS: terminate, exit code 0
        int  21h


; ============================================================================
;  Procedures
; ============================================================================
%include "video.inc"
%include "map.inc"
%include "sprites.inc"
%include "input.inc"
%include "timer.inc"
%include "camera.inc"
%include "hero.inc"
%include "collision.inc"
%include "hud.inc"             ; Module 13 (font.inc is included from inside hud.inc)
%include "rules.inc"
%include "bodies.inc"          ; Module 11 (shared movement)
%include "enemies.inc"
%include "combat.inc"
%include "blocks.inc"          ; Module 12
%include "items.inc"
%include "screens.inc"         ; Module 14 (boxes, big text, all full-screen pictures)
%include "states.inc"          ; Modules 14-15 (state machine, jump table, start / death / win)


; ============================================================================
;  Module 2 colour test (NOT used by the game)
;  Kept only because it is handy to check the palette; the game never calls
;  it. It waits with INT 16h, which only works BEFORE InstallKeyboard.
; ============================================================================

; ----------------------------------------------------------------------------
; ShowColourTest
; Purpose : Module 2 test screen: the 16 palette colours as framed squares,
;           four white pixels in the screen corners, and a pixel at x = 320
;           that must NOT show up (PutPixel must clip it). Waits for a key.
;           The text is drawn with our own font (no BIOS text output).
; Inputs  : none        Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
ShowColourTest:
        pusha
        push word C_BLACK
        call ClearBuffer
        xor  si, si                 ; si = colour number 0..15
.swatch:
        mov  ax, si
        and  ax, 7                  ; column 0..7
        mov  bx, ax
        shl  ax, 5                  ; column * 32
        shl  bx, 2                  ; column * 4
        add  ax, bx                 ; column * 36
        add  ax, 16
        mov  di, ax                 ; di = x of this square
        mov  dx, si
        shr  dx, 3                  ; row 0..1
        mov  bx, dx
        shl  dx, 5                  ; row * 32
        shl  bx, 4                  ; row * 16
        add  dx, bx                 ; row * 48
        add  dx, 48                 ; dx = y of this square
        mov  ax, di
        dec  ax
        push ax                     ; frame: x - 1
        mov  ax, dx
        dec  ax
        push ax                     ; frame: y - 1
        push word 34
        push word 34
        push word C_WHITE
        call FillRect               ; white frame
        push di
        push dx
        push word 32
        push word 32
        push si                     ; colour = loop counter
        call FillRect               ; the colour itself
        inc  si
        cmp  si, 16
        jb   .swatch
        PUTPIXEL 319, 0,   C_WHITE  ; corners: should all be visible
        PUTPIXEL 0,   199, C_WHITE
        PUTPIXEL 319, 199, C_WHITE
        PUTPIXEL 320, 0,   C_YELLOW ; off screen: must NOT appear at (0,1)
        PUTPIXEL -1,  5,   C_YELLOW ; off screen: must NOT appear at (319,4)
        push word 8
        push word 180
        push word msg_test_colours
        push word C_WHITE
        call DrawText               ; our own font, not the BIOS
        call Present
        xor  ah, ah
        int  16h                    ; wait for a key
        popa
        ret


; ============================================================================
;  Data (must stay at the end of the file)
; ============================================================================
%include "data.inc"
%include "level.inc"
%include "art.inc"
