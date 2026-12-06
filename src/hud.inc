; ============================================================================
;  hud.inc  -  Score, coins, lives and the HUD strip                 (Module 13)
;
;  SCORE is a 32-bit number (dd) = two words: [score] low, [score+2] high.
;  AddScore adds with ADD on the low words and ADC (add with carry) on the
;  high words, then clamps the result to 999,999 (= 000F423Fh).
;  Showing it: DrawNumber32 divides the 32-bit number by 10 in two steps
;  (high word first, its remainder flows into the low-word division), pushes
;  the digits, then draws them most significant first.
;
;  HUD (top 16 pixel rows, never scrolls). Labels on the upper text line
;  (y = 0, yellow), values on the lower line (y = 8, white):
;       SCORE 000000   COINS x00   WORLD 1-1   TIME 300   LIVES x03   HEALTH
;  Everything is drawn with our own font (font.inc) into the frame buffer.
; ============================================================================

FONT_HEART_FULL  equ 1              ; character codes for the two heart icons
FONT_HEART_EMPTY equ 2
FONT_SPECIAL_N   equ 13             ; entries in font_special
HUD_LABEL_Y      equ 0
HUD_VALUE_Y      equ 8
HUD_LABEL_COL    equ C_YELLOW       ; label colour
HUD_VALUE_COL    equ C_WHITE        ; value colour
HUD_SCORE_X      equ 4
HUD_COINS_X      equ 64
HUD_WORLD_X      equ 116
HUD_TIME_X       equ 168
HUD_LIVES_X      equ 216
HUD_HEALTH_X     equ 268
MAX_SCORE_LOW    equ 423Fh          ; 999,999 = 000F423Fh
MAX_SCORE_HIGH   equ 000Fh


; ----------------------------------------------------------------------------
; AddScore(low, high)
; Purpose : score := score + (high:low), 32-bit ADD / ADC, then clamped to
;           999,999. Every scoring event in the game calls this.
; Inputs  : [bp+6] = low word of the points   [bp+4] = high word
; Outputs : score        Changes : flags only
; Stack   : push bp, ax ... pop ax, bp; RET 4 removes the 2 inputs.
; ----------------------------------------------------------------------------
AddScore:
        push bp
        mov  bp, sp
        push ax
        mov  ax, [bp+6]
        add  [score], ax            ; low words; carry flag = overflow
        mov  ax, [bp+4]
        adc  [score+2], ax          ; high words + the carry
        cmp  word [score+2], MAX_SCORE_HIGH
        jb   .done                  ; clearly below the limit
        ja   .clamp                 ; clearly above
        cmp  word [score], MAX_SCORE_LOW
        jbe  .done                  ; same high word: compare the low word
.clamp:
        mov  word [score], MAX_SCORE_LOW
        mov  word [score+2], MAX_SCORE_HIGH
.done:
        pop  ax
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; AddLife
; Purpose : lives + 1, but never above MAX_LIVES (99).
; Inputs  : none        Outputs : lives        Changes : flags only
; ----------------------------------------------------------------------------
AddLife:
        cmp  byte [lives], MAX_LIVES
        jae  .done
        inc  byte [lives]
.done:
        ret


; ----------------------------------------------------------------------------
; AddCoin
; Purpose : coins + 1. At COINS_FOR_LIFE (100) the counter goes back to 0 and
;           the player gets one life (no points for that).
; Inputs  : none        Outputs : coins, lives        Changes : flags only
; ----------------------------------------------------------------------------
AddCoin:
        inc  byte [coins]
        cmp  byte [coins], COINS_FOR_LIFE
        jb   .done
        mov  byte [coins], 0
        call AddLife
.done:
        ret


; ----------------------------------------------------------------------------
; DrawChar(x, y, ch, colour)
; Purpose : Draws one 8 x 8 character into the frame buffer (see font.inc).
;           ch is an ASCII code ('0'-'9', 'A'-'Z', ' ', '-', ':', '!', 'x',
;           '>') or FONT_HEART_FULL / FONT_HEART_EMPTY. Unknown codes draw a
;           blank. A character that would not fit fully on the screen is
;           skipped. Index: digits 0-9, letters 10-35, specials 36-43.
;           Registers inside: SI = font bytes, DI = screen offset,
;           BL = current row bits, CX = bits left in the row,
;           DH = rows left, DL = colour, ES = frame buffer.
; Inputs  : [bp+10] = x   [bp+8] = y   [bp+6] = ch   [bp+4] = colour
; Outputs : pixels in the frame buffer        Changes : no registers
; Stack   : PUSHA + ES at the top, POP ES + POPA at .done.
; ----------------------------------------------------------------------------
DrawChar:
        push bp
        mov  bp, sp
        pusha
        push es
        mov  ax, [bp+10]
        cmp  ax, SCREEN_W-8
        ja   .done                  ; x < 0 or x > 312 (unsigned): skip
        mov  bx, [bp+8]
        cmp  bx, SCREEN_H-8
        ja   .done
        ; ---- character code -> index 0..43 in AL ----
        mov  al, [bp+6]
        cmp  al, '0'
        jb   .special
        cmp  al, '9'
        ja   .letter
        sub  al, '0'                ; '0'..'9' -> 0..9
        jmp  .have_index
.letter:
        cmp  al, 'A'
        jb   .special
        cmp  al, 'Z'
        ja   .special
        sub  al, 'A'-10             ; 'A'..'Z' -> 10..35
        jmp  .have_index
.special:
        mov  si, font_special
        mov  cx, FONT_SPECIAL_N
        mov  ah, 36                 ; index of the first special character
.find:
        cmp  al, [si]
        je   .found
        inc  si
        inc  ah
        dec  cx
        jnz  .find
        mov  ah, 36                 ; not in the list: draw a blank (space)
.found:
        mov  al, ah
.have_index:
        xor  ah, ah
        shl  ax, 3                  ; index * 8 bytes per character
        mov  si, font_data
        add  si, ax
        ; ---- screen offset = y*320 + x ----
        mov  ax, bx
        shl  ax, 8                  ; y * 256
        shl  bx, 6                  ; y * 64
        add  ax, bx
        add  ax, [bp+10]
        mov  di, ax
        mov  es, [fb_seg]
        mov  dl, [bp+4]             ; colour
        mov  dh, 8                  ; 8 rows
.row:
        mov  bl, [si]
        inc  si
        mov  cx, 8
.bit:
        shl  bl, 1                  ; leftmost remaining bit -> carry
        jnc  .skip
        mov  [es:di], dl            ; bit set: paint the pixel
.skip:
        inc  di
        dec  cx
        jnz  .bit
        add  di, SCREEN_W-8         ; start of the next screen row
        dec  dh
        jnz  .row
.done:
        pop  es
        popa
        pop  bp
        ret  8


; ----------------------------------------------------------------------------
; DrawText(x, y, address, colour)
; Purpose : Draws a zero-terminated string, 8 pixels per character.
; Inputs  : [bp+10] = x   [bp+8] = y   [bp+6] = address   [bp+4] = colour
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawText:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+6]
        mov  di, [bp+10]            ; DI = x of the next character
.next:
        mov  al, [si]
        inc  si
        test al, al
        jz   .done
        xor  ah, ah
        push di
        push word [bp+8]
        push ax
        push word [bp+4]
        call DrawChar
        add  di, 8
        jmp  .next
.done:
        popa
        pop  bp
        ret  8


; ----------------------------------------------------------------------------
; DrawNumber(x, y, value, digits, colour)
; Purpose : Draws a 16-bit unsigned number with exactly 'digits' digits,
;           zero-padded on the left (too long numbers lose their top digits).
;           Divides by 10 'digits' times, pushing each remainder (the least
;           significant digit goes in first), then pops them (most
;           significant first) and draws them.
; Inputs  : [bp+12] = x   [bp+10] = y   [bp+8] = value   [bp+6] = digits (>= 1)
;           [bp+4] = colour
; Outputs : pixels in the frame buffer        Changes : no registers
; Stack   : the digits pushed in .divide are all popped in .show.
; ----------------------------------------------------------------------------
DrawNumber:
        push bp
        mov  bp, sp
        pusha
        mov  ax, [bp+8]
        mov  cx, [bp+6]
        mov  si, cx                 ; SI = number of digits to show
        mov  bx, 10
.divide:
        xor  dx, dx
        div  bx                     ; AX = quotient, DX = last digit
        push dx
        dec  cx
        jnz  .divide
        mov  di, [bp+12]            ; DI = x of the next digit
.show:
        pop  ax
        add  ax, '0'
        push di
        push word [bp+10]
        push ax
        push word [bp+4]
        call DrawChar
        add  di, 8
        dec  si
        jnz  .show
        popa
        pop  bp
        ret  10


; ----------------------------------------------------------------------------
; DrawNumber32(x, y, low, high, digits, colour)
; Purpose : Same as DrawNumber for a 32-bit number (the score). The division
;           by 10 is done in two DIV steps: first the high word (SI), then
;           the low word (DI) with the remainder of step one already in DX.
; Inputs  : [bp+14] = x   [bp+12] = y   [bp+10] = low word   [bp+8] = high word
;           [bp+6] = digits (>= 1)   [bp+4] = colour
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawNumber32:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+8]             ; SI = high word (becomes its quotient)
        mov  di, [bp+10]            ; DI = low word (becomes its quotient)
        mov  cx, [bp+6]
        mov  bx, 10
.divide:
        xor  dx, dx
        mov  ax, si
        div  bx                     ; high / 10, remainder in DX
        mov  si, ax
        mov  ax, di
        div  bx                     ; (remainder:low) / 10, new remainder in DX
        mov  di, ax
        push dx                     ; DX = this digit
        dec  cx
        jnz  .divide
        mov  cx, [bp+6]
        mov  bx, [bp+14]            ; BX = x of the next digit
.show:
        pop  ax
        add  ax, '0'
        push bx
        push word [bp+12]
        push ax
        push word [bp+4]
        call DrawChar
        add  bx, 8
        dec  cx
        jnz  .show
        popa
        pop  bp
        ret  12


; ----------------------------------------------------------------------------
; DrawHUD
; Purpose : Draws the HUD strip (frame order step 9, after Mario). Black
;           background, then the labels, then the values. HEALTH shows one
;           filled and one empty heart for Small, two filled for Super.
; Inputs  : score, coins, time_left, lives, hero_hp
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawHUD:
        pusha
        FILLRECT 0, 0, SCREEN_W, TILE_SIZE, C_BLACK
        ; ---- labels ----
        push word HUD_SCORE_X
        push word HUD_LABEL_Y
        push word hud_l_score
        push word HUD_LABEL_COL
        call DrawText
        push word HUD_COINS_X
        push word HUD_LABEL_Y
        push word hud_l_coins
        push word HUD_LABEL_COL
        call DrawText
        push word HUD_WORLD_X
        push word HUD_LABEL_Y
        push word hud_l_world
        push word HUD_LABEL_COL
        call DrawText
        push word HUD_TIME_X
        push word HUD_LABEL_Y
        push word hud_l_time
        push word HUD_LABEL_COL
        call DrawText
        push word HUD_LIVES_X
        push word HUD_LABEL_Y
        push word hud_l_lives
        push word HUD_LABEL_COL
        call DrawText
        push word HUD_HEALTH_X
        push word HUD_LABEL_Y
        push word hud_l_health
        push word HUD_LABEL_COL
        call DrawText
        ; ---- values ----
        push word HUD_SCORE_X
        push word HUD_VALUE_Y
        push word [score]
        push word [score+2]
        push word 6
        push word HUD_VALUE_COL
        call DrawNumber32
        push word HUD_COINS_X       ; "x" then two digits
        push word HUD_VALUE_Y
        push word 'x'
        push word HUD_VALUE_COL
        call DrawChar
        xor  ax, ax
        mov  al, [coins]
        push word HUD_COINS_X+8
        push word HUD_VALUE_Y
        push ax
        push word 2
        push word HUD_VALUE_COL
        call DrawNumber
        push word HUD_WORLD_X
        push word HUD_VALUE_Y
        push word hud_v_world
        push word HUD_VALUE_COL
        call DrawText
        push word HUD_TIME_X
        push word HUD_VALUE_Y
        push word [time_left]
        push word 3
        push word HUD_VALUE_COL
        call DrawNumber
        push word HUD_LIVES_X
        push word HUD_VALUE_Y
        push word 'x'
        push word HUD_VALUE_COL
        call DrawChar
        xor  ax, ax
        mov  al, [lives]
        push word HUD_LIVES_X+8
        push word HUD_VALUE_Y
        push ax
        push word 2
        push word HUD_VALUE_COL
        call DrawNumber
        ; ---- hearts: the first is always full, the second only when Super ----
        push word HUD_HEALTH_X
        push word HUD_VALUE_Y
        push word FONT_HEART_FULL
        push word C_RED
        call DrawChar
        mov  ax, FONT_HEART_EMPTY
        cmp  byte [hero_hp], 2
        jb   .second_ok
        mov  ax, FONT_HEART_FULL
.second_ok:
        push word HUD_HEALTH_X+10
        push word HUD_VALUE_Y
        push ax
        push word C_RED
        call DrawChar
        popa
        ret


; ---- data used only by this module ----------------------------------------
font_special    db ' ', '-', ':', '!', 'x', '>', FONT_HEART_FULL, FONT_HEART_EMPTY, '+', '=', '#', '|', ','
hud_l_score     db "SCORE", 0
hud_l_coins     db "COINS", 0
hud_l_world     db "WORLD", 0
hud_l_time      db "TIME", 0
hud_l_lives     db "LIVES", 0
hud_l_health    db "HEALTH", 0
hud_v_world     db "1-1", 0

%include "font.inc"
