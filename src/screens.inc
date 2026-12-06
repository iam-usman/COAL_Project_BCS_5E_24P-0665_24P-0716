; ============================================================================
;  screens.inc  -  Boxes, big text and every full-screen picture      (Module 14)
;
;  Everything here only DRAWS into the frame buffer (no keys, no state changes).
;  states.inc decides WHEN a picture is shown and calls Present.
;
;  Helpers (all follow the project calling convention, see video.inc):
;    DrawBox          filled rectangle with a border
;    GlyphAddress     address of the 8 font bytes of a character
;    DrawCharScaled   one font character, every font pixel drawn as an n x n block
;    StrLen           length of a zero-terminated string
;    DrawTextScaled   a string at scale n (scale 1 = the normal DrawText)
;    DrawTextCentered a string centred between the left and right screen edge
;    DrawNumberScaled a number with a fixed digit count at scale n
;    DrawScoreScaled  the 32-bit score (6 digits) at scale n
;    DrawBrickBorder  the brick frame of the title screen
;  Pictures:
;    DrawTitleStatic, DrawTitleMenu, DrawPauseBox, DrawLifeLostScreen,
;    DrawGameOverScreen, DrawCompleteScreen, DrawWorld, DrawStatusBar
;  The font is upper case only: every text on a screen is written in capitals.
; ============================================================================

BOX_BORDER      equ 2               ; border thickness of every box (pixels)


; ----------------------------------------------------------------------------
; DrawBox(x, y, w, h, fill, border)
; Purpose : Draws a rectangle of colour 'border' and, inside it, a smaller
;           rectangle of colour 'fill' that is BOX_BORDER pixels narrower on
;           every side. Both are FillRect calls, so the box is clipped.
; Inputs  : [bp+14] = x   [bp+12] = y   [bp+10] = w   [bp+8] = h
;           [bp+6] = fill colour   [bp+4] = border colour
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawBox:
        push bp
        mov  bp, sp
        push ax
        push word [bp+14]           ; outer rectangle in the border colour
        push word [bp+12]
        push word [bp+10]
        push word [bp+8]
        push word [bp+4]
        call FillRect
        mov  ax, [bp+14]
        add  ax, BOX_BORDER
        push ax                     ; inner x
        mov  ax, [bp+12]
        add  ax, BOX_BORDER
        push ax                     ; inner y
        mov  ax, [bp+10]
        sub  ax, 2*BOX_BORDER
        push ax                     ; inner width
        mov  ax, [bp+8]
        sub  ax, 2*BOX_BORDER
        push ax                     ; inner height
        push word [bp+6]            ; fill colour
        call FillRect
        pop  ax
        pop  bp
        ret  12


; ----------------------------------------------------------------------------
; GlyphAddress(ch)
; Purpose : Finds the 8 font bytes of a character with the same rules as
;           DrawChar (digits 0-9, letters A-Z, then the list font_special).
;           Unknown characters give the blank space glyph.
; Inputs  : [bp+4] = character code
; Outputs : AX = address of the 8 bytes in font_data
; Changes : AX and flags only
; ----------------------------------------------------------------------------
GlyphAddress:
        push bp
        mov  bp, sp
        push cx
        push si
        mov  al, [bp+4]
        cmp  al, '0'
        jb   .special
        cmp  al, '9'
        ja   .letter
        sub  al, '0'                ; '0'..'9' -> index 0..9
        jmp  .index
.letter:
        cmp  al, 'A'
        jb   .special
        cmp  al, 'Z'
        ja   .special
        sub  al, 'A'-10             ; 'A'..'Z' -> index 10..35
        jmp  .index
.special:
        mov  si, font_special       ; search the list of special characters
        mov  cx, FONT_SPECIAL_N
        mov  ah, 36                 ; index of the first special character
.find:
        cmp  al, [si]
        je   .found
        inc  si
        inc  ah
        dec  cx
        jnz  .find
        mov  ah, 36                 ; not in the list: blank
.found:
        mov  al, ah
.index:
        xor  ah, ah
        shl  ax, 3                  ; 8 bytes per character
        add  ax, font_data
        pop  si
        pop  cx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; DrawCharScaled(x, y, ch, colour, scale)
; Purpose : Draws one 8 x 8 font character, but every set font pixel becomes a
;           scale x scale square (FillRect). scale 3 gives a 24 x 24 letter.
; Inputs  : [bp+12] = x   [bp+10] = y   [bp+8] = ch   [bp+6] = colour
;           [bp+4] = scale (>= 1)
; Outputs : pixels in the frame buffer        Changes : no registers
; Inside  : SI = font bytes, BX = y of this row, DX = rows left,
;           DI = x of this column, CX = columns left, AL = bits of the row.
; ----------------------------------------------------------------------------
DrawCharScaled:
        push bp
        mov  bp, sp
        pusha
        push word [bp+8]
        call GlyphAddress
        mov  si, ax                 ; SI = the 8 row bytes
        mov  bx, [bp+10]            ; BX = y of the current font row
        mov  dx, 8                  ; DX = font rows left
.row:
        mov  al, [si]
        inc  si
        mov  di, [bp+12]            ; DI = x of the current font column
        mov  cx, 8                  ; CX = font columns left
.col:
        shl  al, 1                  ; leftmost bit -> carry
        jnc  .skip
        push di                     ; x
        push bx                     ; y
        push word [bp+4]            ; width  = scale
        push word [bp+4]            ; height = scale
        push word [bp+6]            ; colour
        call FillRect               ; FillRect keeps every register
.skip:
        add  di, [bp+4]
        dec  cx
        jnz  .col
        add  bx, [bp+4]
        dec  dx
        jnz  .row
        popa
        pop  bp
        ret  10


; ----------------------------------------------------------------------------
; StrLen(address)
; Purpose : Counts the characters of a zero-terminated string.
; Inputs  : [bp+4] = address of the string
; Outputs : AX = length        Changes : AX and flags only
; ----------------------------------------------------------------------------
StrLen:
        push bp
        mov  bp, sp
        push si
        mov  si, [bp+4]
        xor  ax, ax
.next:
        cmp  byte [si], 0
        je   .done
        inc  si
        inc  ax
        jmp  .next
.done:
        pop  si
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; DrawTextScaled(x, y, address, colour, scale)
; Purpose : Draws a zero-terminated string at scale 'scale'; every character
;           is 8*scale pixels wide. Scale 1 uses the plain DrawText.
; Inputs  : [bp+12] = x   [bp+10] = y   [bp+8] = address   [bp+6] = colour
;           [bp+4] = scale
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawTextScaled:
        push bp
        mov  bp, sp
        pusha
        cmp  word [bp+4], 1
        jne  .scaled
        push word [bp+12]           ; scale 1: the normal text routine
        push word [bp+10]
        push word [bp+8]
        push word [bp+6]
        call DrawText
        jmp  .done
.scaled:
        mov  si, [bp+8]             ; SI = next character
        mov  di, [bp+12]            ; DI = x of the next character
        mov  bx, [bp+4]
        shl  bx, 3                  ; BX = 8 * scale = distance between characters
.next:
        mov  al, [si]
        inc  si
        test al, al
        jz   .done
        xor  ah, ah
        push di
        push word [bp+10]
        push ax
        push word [bp+6]
        push word [bp+4]
        call DrawCharScaled
        add  di, bx
        jmp  .next
.done:
        popa
        pop  bp
        ret  10


; ----------------------------------------------------------------------------
; DrawTextCentered(y, address, colour, scale)
; Purpose : x = (320 - length * 8 * scale) / 2, then DrawTextScaled. A text
;           that is wider than the screen starts at x = 0.
; Inputs  : [bp+10] = y   [bp+8] = address   [bp+6] = colour   [bp+4] = scale
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawTextCentered:
        push bp
        mov  bp, sp
        pusha
        push word [bp+8]
        call StrLen                 ; AX = number of characters
        mov  bx, [bp+4]
        shl  bx, 3                  ; BX = 8 * scale
        mul  bx                     ; DX:AX = text width in pixels (DX = 0)
        mov  cx, SCREEN_W
        sub  cx, ax
        jnc  .fits
        xor  cx, cx                 ; too wide: start at the left edge
.fits:
        shr  cx, 1                  ; half of the free space
        push cx                     ; x
        push word [bp+10]           ; y
        push word [bp+8]            ; address
        push word [bp+6]            ; colour
        push word [bp+4]            ; scale
        call DrawTextScaled
        popa
        pop  bp
        ret  8


; ----------------------------------------------------------------------------
; DrawNumberScaled(x, y, value, digits, colour, scale)
; Purpose : Like DrawNumber (exactly 'digits' digits, zero padded) but at scale
;           'scale'. Divide by 10 'digits' times pushing the remainders, then
;           pop them (most significant first) and draw them.
; Inputs  : [bp+14] = x   [bp+12] = y   [bp+10] = value   [bp+8] = digits (>= 1)
;           [bp+6] = colour   [bp+4] = scale
; Outputs : pixels in the frame buffer        Changes : no registers
; Stack   : every digit pushed in .divide is popped in .show.
; ----------------------------------------------------------------------------
DrawNumberScaled:
        push bp
        mov  bp, sp
        pusha
        mov  ax, [bp+10]
        mov  cx, [bp+8]
        mov  si, cx                 ; SI = digits to show
        mov  bx, 10
.divide:
        xor  dx, dx
        div  bx
        push dx                     ; last digit
        dec  cx
        jnz  .divide
        mov  di, [bp+14]            ; DI = x of the next digit
        mov  bx, [bp+4]
        shl  bx, 3                  ; BX = width of one digit cell
.show:
        pop  ax
        add  ax, '0'
        push di
        push word [bp+12]
        push ax
        push word [bp+6]
        push word [bp+4]
        call DrawCharScaled
        add  di, bx
        dec  si
        jnz  .show
        popa
        pop  bp
        ret  12


; ----------------------------------------------------------------------------
; DrawScoreScaled(x, y, low, high, colour, scale)
; Purpose : Draws a 32-bit score (at most 999,999) with 6 digits at scale
;           'scale'. 32-bit / 1000 = first three digits (the quotient fits in
;           one word because the score is clamped), the remainder = last three.
; Inputs  : [bp+14] = x   [bp+12] = y   [bp+10] = low word   [bp+8] = high word
;           [bp+6] = colour   [bp+4] = scale
; Outputs : pixels in the frame buffer        Changes : no registers
; ----------------------------------------------------------------------------
DrawScoreScaled:
        push bp
        mov  bp, sp
        pusha
        mov  dx, [bp+8]
        mov  ax, [bp+10]
        mov  bx, 1000
        div  bx                     ; AX = score / 1000, DX = score mod 1000
        mov  si, dx                 ; SI = the last three digits
        push word [bp+14]
        push word [bp+12]
        push ax                     ; first three digits
        push word 3
        push word [bp+6]
        push word [bp+4]
        call DrawNumberScaled
        mov  ax, [bp+4]
        mov  bx, 24
        mul  bx                     ; AX = 3 digits * 8 * scale
        add  ax, [bp+14]            ; x of the last three digits
        push ax
        push word [bp+12]
        push si
        push word 3
        push word [bp+6]
        push word [bp+4]
        call DrawNumberScaled
        popa
        pop  bp
        ret  12


; ----------------------------------------------------------------------------
; DrawBrickBorder
; Purpose : Frames the whole screen with our brick tile (TILE_BRICK): top and
;           bottom rows, left and right columns, 16 pixels thick. The last
;           tile of each column is drawn at y = 168 so it meets the bottom row
;           (it overlaps the tile above, which is invisible: same picture).
; Inputs  : none        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawBrickBorder:
        pusha
        xor  si, si                 ; SI = x of the next tile (top and bottom row)
.horizontal:
        push si
        push word 0
        push word TILE_BRICK
        call DrawTile
        push si
        push word SCREEN_H-TILE_SIZE
        push word TILE_BRICK
        call DrawTile
        add  si, TILE_SIZE
        cmp  si, SCREEN_W
        jb   .horizontal
        mov  si, TILE_SIZE          ; SI = y of the next tile (left and right column)
.vertical:
        push word 0
        push si
        push word TILE_BRICK
        call DrawTile
        push word SCREEN_W-TILE_SIZE
        push si
        push word TILE_BRICK
        call DrawTile
        add  si, TILE_SIZE
        cmp  si, SCREEN_H-2*TILE_SIZE
        jb   .vertical
        push word 0                 ; last pair at y = 168
        push word SCREEN_H-2*TILE_SIZE
        push word TILE_BRICK
        call DrawTile
        push word SCREEN_W-TILE_SIZE
        push word SCREEN_H-2*TILE_SIZE
        push word TILE_BRICK
        call DrawTile
        popa
        ret


; ----------------------------------------------------------------------------
; DrawWorld
; Purpose : The moving part of the playing picture (frame order step 9, first
;           half): sky, map, items, enemies. Used while PLAYING and also for
;           the frozen picture behind the death and win animations.
; Inputs  : camera_x and the tables        Outputs : pixels        Changes : none
; ----------------------------------------------------------------------------
DrawWorld:
        push word C_SKY
        call ClearBuffer
        push word [camera_x]
        call DrawMap
        call DrawItems
        call DrawEnemies
        ret


; ----------------------------------------------------------------------------
; DrawStatusBar
; Purpose : Second half of step 9: the HUD on top and the black strip at the
;           bottom (y >= 192). Drawn after Mario so nothing covers them.
; Inputs  : HUD variables        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawStatusBar:
        call DrawHUD
        FILLRECT 0, VIEW_H, SCREEN_W, SCREEN_H-VIEW_H, C_BLACK
        ret


; ----------------------------------------------------------------------------
; DrawTitleStatic
; Purpose : The part of the title screen that never changes (drawn once when
;           the title is entered; the frame buffer keeps it): blue sky, brick
;           frame, "SUPER MARIO" at scale 3 in red with a dark shadow,
;           "E N G I N E", the ground strip with Mario and a Goomba standing on
;           it and the team plate on the ground (two lines, because the whole
;           text would be 320 pixels wide and the strip is 288).
; Inputs  : none        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawTitleStatic:
        pusha
        push word C_SKY
        call ClearBuffer
        call DrawBrickBorder
        mov  si, TILE_SIZE          ; ground strip: 2 rows of 18 tiles inside the frame
.ground:
        push si
        push word 152
        push word TILE_GROUND
        call DrawTile
        push si
        push word 168
        push word TILE_GROUND
        call DrawTile
        add  si, TILE_SIZE
        cmp  si, SCREEN_W-TILE_SIZE
        jb   .ground
        push word 31                ; title shadow (3 px right and down)
        push word 29
        push word str_title
        push word C_DBROWN
        push word 3
        call DrawTextScaled
        push word 28                ; title: 11 letters * 24 px = 264 px, x = 28
        push word 26
        push word str_title
        push word C_RED
        push word 3
        call DrawTextScaled
        push word 74                ; subtitle shadow
        push word 64
        push word str_engine
        push word C_DBROWN
        push word 2
        call DrawTextScaled
        push word 72                ; subtitle: 11 chars * 16 px = 176 px, x = 72
        push word 62
        push word str_engine
        push word C_WHITE
        push word 2
        call DrawTextScaled
        DRAWSPRITE 40, 136, spr_hero_stand, 0       ; feet on the ground strip (y = 152)
        DRAWSPRITE 264, 136, spr_goomba_a, 0
        FILLRECT 36, 156, 248, 24, C_BLACK          ; dark plate for the team text
        push word 159
        push word str_group
        push word C_WHITE
        push word 1
        call DrawTextCentered
        push word 169
        push word str_names
        push word C_WHITE
        push word 1
        call DrawTextCentered
        popa
        ret


; ----------------------------------------------------------------------------
; DrawTitleMenu
; Purpose : The menu box of the title screen: black box with a white border,
;           "START GAME" and "EXIT". The selected line (menu_sel) is yellow and
;           has the ">" marker in front of it, the other line is white.
;           Redrawn every title frame (the box covers the old marker).
; Inputs  : menu_sel        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawTitleMenu:
        pusha
        push word 88
        push word 92
        push word 144
        push word 56
        push word C_BLACK
        push word C_WHITE
        call DrawBox
        mov  bx, C_WHITE            ; BX = colour of START GAME
        mov  dx, C_WHITE            ; DX = colour of EXIT
        cmp  byte [menu_sel], 0
        jne  .exit_selected
        mov  bx, C_YELLOW
        mov  si, 104                ; SI = y of the marker line
        jmp  .marker
.exit_selected:
        mov  dx, C_YELLOW
        mov  si, 124
.marker:
        push word 104
        push si
        push word '>'
        push word C_YELLOW
        call DrawChar
        push word 120
        push word 104
        push word str_start
        push bx
        call DrawText
        push word 120
        push word 124
        push word str_exit
        push dx
        call DrawText
        popa
        ret


; ----------------------------------------------------------------------------
; DrawPauseBox
; Purpose : Draws the pause box on top of the frozen picture: black box with a
;           white border, "P A U S E D" in big yellow spaced letters and
;           "PRESS P TO RESUME" below. The world is not redrawn.
; Inputs  : none        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawPauseBox:
        pusha
        push word 56
        push word 68
        push word 208
        push word 64
        push word C_BLACK
        push word C_WHITE
        call DrawBox
        push word 80
        push word str_paused
        push word C_YELLOW
        push word 2
        call DrawTextCentered
        push word 108
        push word str_resume
        push word C_WHITE
        push word 1
        call DrawTextCentered
        popa
        ret


; ----------------------------------------------------------------------------
; DrawLifeLostScreen
; Purpose : Black screen: "WORLD 1-1", Mario's picture with a big "x" and the
;           lives left in large digits (scale 3), and "LIVES LEFT" in yellow.
; Inputs  : lives        Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawLifeLostScreen:
        pusha
        push word C_BLACK
        call ClearBuffer
        push word 36
        push word str_world
        push word C_WHITE
        push word 2
        call DrawTextCentered
        DRAWSPRITE 104, 84, spr_hero_stand, 0
        push word 136
        push word 80
        push word 'x'
        push word C_WHITE
        push word 3
        call DrawCharScaled
        xor  ax, ax
        mov  al, [lives]
        push word 168
        push word 80
        push ax
        push word 2
        push word C_WHITE
        push word 3
        call DrawNumberScaled
        push word 128
        push word str_liveleft
        push word C_YELLOW
        push word 2
        call DrawTextCentered
        popa
        ret


; ----------------------------------------------------------------------------
; DrawGameOverScreen
; Purpose : Black screen with a red border: "G A M E   O V E R" (red, big,
;           spaced), final score (white), coins and time left (yellow) and
;           "PRESS ENTER FOR THE TITLE" (green). The text is left-aligned at
;           fixed x positions that were worked out as (320 - width) / 2.
; Inputs  : score, coins, time_left        Outputs : pixels
; Changes : no registers
; ----------------------------------------------------------------------------
DrawGameOverScreen:
        pusha
        push word C_BLACK
        call ClearBuffer
        push word 4
        push word 4
        push word 312
        push word 192
        push word C_BLACK
        push word C_RED
        call DrawBox
        push word 44
        push word str_gameover
        push word C_RED
        push word 2
        call DrawTextCentered
        push word 84                ; "FINAL SCORE: " = 13 chars = 104 px, + 6 digits = 152 px
        push word 92
        push word str_final
        push word C_WHITE
        call DrawText
        push word 188
        push word 92
        push word [score]
        push word [score+2]
        push word 6
        push word C_WHITE
        call DrawNumber32
        push word 124               ; "COINS: " 56 px + 2 digits
        push word 116
        push word str_coinsc
        push word C_YELLOW
        call DrawText
        xor  ax, ax
        mov  al, [coins]
        push word 180
        push word 116
        push ax
        push word 2
        push word C_YELLOW
        call DrawNumber
        push word 124               ; "TIME: " 48 px + 3 digits
        push word 132
        push word str_timec
        push word C_YELLOW
        call DrawText
        push word 172
        push word 132
        push word [time_left]
        push word 3
        push word C_YELLOW
        call DrawNumber
        push word 168
        push word str_pressgo
        push word C_LGREEN
        push word 1
        call DrawTextCentered
        popa
        ret


; ----------------------------------------------------------------------------
; DrawCompleteScreen
; Purpose : "LEVEL COMPLETE!" screen (dark background, yellow border):
;             SCORE        score before the time bonus
;             COINS        x nn
;             TIME LEFT    nnn x 50 = bbbbb
;             TIME BONUS   + bbbbb
;             FINAL SCORE  the score after the bonus (yellow, scale 2)
;           and "PRESS ENTER TO CONTINUE" in green.
;           The bonus was already added to 'score' by EnterComplete.
; Inputs  : score_before, coins, time_left, time_bonus, score
; Outputs : pixels        Changes : no registers
; ----------------------------------------------------------------------------
DrawCompleteScreen:
        pusha
        push word C_BLACK
        call ClearBuffer
        push word 4
        push word 4
        push word 312
        push word 192
        push word C_BLACK
        push word C_YELLOW
        call DrawBox
        push word 20
        push word str_complete
        push word C_YELLOW
        push word 2
        call DrawTextCentered
        ; ---- labels (x = 24, white) ----
        push word 24
        push word 56
        push word str_l_score
        push word C_WHITE
        call DrawText
        push word 24
        push word 76
        push word str_l_coins
        push word C_WHITE
        call DrawText
        push word 24
        push word 96
        push word str_l_timeleft
        push word C_WHITE
        call DrawText
        push word 24
        push word 116
        push word str_l_bonus
        push word C_WHITE
        call DrawText
        ; ---- values (x = 144) ----
        push word 144
        push word 56
        push word [score_before]
        push word [score_before+2]
        push word 6
        push word C_WHITE
        call DrawNumber32
        push word 144
        push word 76
        push word 'x'
        push word C_YELLOW
        call DrawChar
        xor  ax, ax
        mov  al, [coins]
        push word 160
        push word 76
        push ax
        push word 2
        push word C_YELLOW
        call DrawNumber
        push word 144               ; "nnn"
        push word 96
        push word [time_left]
        push word 3
        push word C_WHITE
        call DrawNumber
        push word 168               ; " x 50 = "
        push word 96
        push word str_times50
        push word C_WHITE
        call DrawText
        push word 232               ; "bbbbb"
        push word 96
        push word [time_bonus]
        push word 5
        push word C_WHITE
        call DrawNumber
        push word 216               ; "+" under the "=" ...
        push word 116
        push word '+'
        push word C_LGREEN
        call DrawChar
        push word 232               ; ... and the same bonus number
        push word 116
        push word [time_bonus]
        push word 5
        push word C_LGREEN
        call DrawNumber
        ; ---- final score: label and number at scale 2, yellow ----
        push word 24
        push word 144
        push word str_l_final
        push word C_YELLOW
        push word 2
        call DrawTextScaled
        push word 212
        push word 144
        push word [score]
        push word [score+2]
        push word C_YELLOW
        push word 2
        call DrawScoreScaled
        push word 174
        push word str_presscont
        push word C_LGREEN
        push word 1
        call DrawTextCentered
        popa
        ret


; ---- texts used only by this module (zero-terminated, capitals only) --------
str_title       db "SUPER MARIO", 0
str_engine      db "E N G I N E", 0
str_start       db "START GAME", 0
str_exit        db "EXIT", 0
str_group       db "GROUP #10", 0
str_names       db "MUHAMMAD USMAN, ABDUL MUQEET", 0
str_paused      db "P A U S E D", 0
str_resume      db "PRESS P TO RESUME", 0
str_world       db "WORLD 1-1", 0
str_liveleft    db "LIVES LEFT", 0
str_gameover    db "G A M E   O V E R", 0
str_final       db "FINAL SCORE: ", 0
str_coinsc      db "COINS: ", 0
str_timec       db "TIME: ", 0
str_pressgo     db "PRESS ENTER FOR THE TITLE", 0
str_complete    db "LEVEL COMPLETE!", 0
str_l_score     db "SCORE", 0
str_l_coins     db "COINS", 0
str_l_timeleft  db "TIME LEFT", 0
str_l_bonus     db "TIME BONUS", 0
str_l_final     db "FINAL SCORE", 0
str_times50     db " x 50 = ", 0
str_presscont   db "PRESS ENTER TO CONTINUE", 0
