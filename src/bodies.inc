; ============================================================================
;  bodies.inc  -  Movement of 16 x 16 bodies (enemies, shells, mushrooms)  (Module 11)
;
;  Shared by enemies.inc and items.inc. A "body" is any 12-byte record with the
;  EN_* layout (see enemies.inc). How a body moves, in short:
;    sideways : one pixel at a time; the column in front of the box is tested at
;               its top and bottom row with TileSolid; solid -> vx := -vx.
;               With the ledge guard (Koopa) it also turns where the ground ends.
;    vertical : standing (solid tile under the left or right foot) -> vy = 0;
;               otherwise vy += GRAVITY (max MAX_FALL) and it falls pixel by pixel.
; ============================================================================

; ----------------------------------------------------------------------------
; BodyGrounded(ptr)
; Purpose : Is there solid ground right under the 16 x 16 body of a record?
;           (row y+16, at its left column x or its right column x+15)
; Inputs  : [bp+4] = record address
; Outputs : CF = 1 standing, CF = 0 in the air        Changes : flags only
; ----------------------------------------------------------------------------
BodyGrounded:
        push bp
        mov  bp, sp
        push ax
        push bx
        push si
        mov  si, [bp+4]
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        add  bx, TILE_SIZE          ; BX = row just below the feet
        mov  ax, [si+EN_X]
        push ax
        push bx
        call TileSolid
        jc   .done
        add  ax, TILE_SIZE-1        ; right foot
        push ax
        push bx
        call TileSolid              ; its carry is the answer
.done:
        pop  si
        pop  bx
        pop  ax
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; BodyColumnBlocked(ptr, px, ledge)
; Purpose : Can the body NOT step into the pixel column px? Blocked when the
;           tile at (px, y) or (px, y+15) is solid; with ledge <> 0 also when
;           the body stands on the ground and the tile at (px, y+16) is empty.
; Inputs  : [bp+8] = record   [bp+6] = px (signed)   [bp+4] = ledge flag
; Outputs : CF = 1 blocked, CF = 0 free        Changes : flags only
; ----------------------------------------------------------------------------
BodyColumnBlocked:
        push bp
        mov  bp, sp
        push ax
        push bx
        push si
        mov  si, [bp+8]
        mov  bl, [si+EN_Y+1]
        xor  bh, bh                 ; BX = top row of the body
        push word [bp+6]
        push bx
        call TileSolid
        jc   .blocked
        mov  ax, bx
        add  ax, TILE_SIZE-1        ; bottom row of the body
        push word [bp+6]
        push ax
        call TileSolid
        jc   .blocked
        cmp  word [bp+4], 0
        je   .free                  ; no ledge guard
        push si
        call BodyGrounded
        jnc  .free                  ; in the air: no ledge test
        mov  ax, bx
        add  ax, TILE_SIZE          ; row below the feet, in the new column
        push word [bp+6]
        push ax
        call TileSolid
        jc   .free                  ; floor ahead: go on
.blocked:
        stc
        jmp  .done
.free:
        clc
.done:
        pop  si
        pop  bx
        pop  ax
        pop  bp
        ret  6


; ----------------------------------------------------------------------------
; BodyMoveX(ptr, ledge)
; Purpose : Moves the body sideways by vx (8.8): the low byte goes into the
;           fraction EN_XF, its carry plus the sign-extended high byte is the
;           number of whole pixels (same method as HeroMoveX). One pixel per
;           step; blocked (see top of file) -> vx := -vx and stop.
; Inputs  : [bp+6] = record address   [bp+4] = ledge guard (0 or 1)
; Outputs : EN_X, EN_XF, EN_VX; CF = 1 if the body turned around
; Changes : flags only        Stack: PUSHA/POPA (they keep the flags)
; ----------------------------------------------------------------------------
BodyMoveX:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+6]
        mov  ax, [si+EN_VX]
        add  [si+EN_XF], al         ; fraction; CF = carry into whole pixels
        mov  al, ah
        cbw                         ; AX = signed whole pixels (MOV/CBW keep CF)
        adc  ax, 0
        mov  cx, ax                 ; CX = pixels to move
.again:
        test cx, cx
        jz   .free
        js   .left
        mov  di, [si+EN_X]
        add  di, TILE_SIZE          ; first column right of the body
        push si
        push di
        push word [bp+4]
        call BodyColumnBlocked
        jc   .turn
        inc  word [si+EN_X]
        dec  cx
        jmp  .again
.left:
        mov  di, [si+EN_X]
        dec  di                     ; first column left of the body
        push si
        push di
        push word [bp+4]
        call BodyColumnBlocked
        jc   .turn
        dec  word [si+EN_X]
        inc  cx
        jmp  .again
.turn:
        neg  word [si+EN_VX]        ; walk (or slide) the other way
        mov  byte [si+EN_XF], 0
        stc
        jmp  .done
.free:
        clc
.done:
        popa
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; BodyMoveY(ptr)
; Purpose : Gravity for a body. Standing (BodyGrounded) -> vy = 0, fraction 0.
;           In the air -> vy = min(vy + GRAVITY, MAX_FALL), then fall by the
;           whole pixels of y + vy, one pixel at a time, stopping on landing.
; Inputs  : [bp+4] = record address
; Outputs : EN_Y, EN_VY; CF = 1 if the body stands on the ground afterwards
; Changes : flags only
; ----------------------------------------------------------------------------
BodyMoveY:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+4]
        push si
        call BodyGrounded
        jnc  .air
.land:
        mov  word [si+EN_VY], 0
        mov  byte [si+EN_Y], 0      ; fraction 0: exactly on the tile top
        stc
        jmp  .done
.air:
        mov  ax, [si+EN_VY]
        add  ax, GRAVITY
        cmp  ax, MAX_FALL
        jle  .vy_ok
        mov  ax, MAX_FALL
.vy_ok:
        mov  [si+EN_VY], ax
        mov  ax, [si+EN_Y]
        mov  dx, ax                 ; DX = old y (8.8)
        add  ax, [si+EN_VY]
        mov  [si+EN_Y], al          ; new fraction
        sub  ah, dh                 ; whole pixels to fall
        mov  al, ah
        xor  ah, ah
        mov  cx, ax
.step:
        test cx, cx
        jz   .still_air
        push si
        call BodyGrounded
        jc   .land
        inc  byte [si+EN_Y+1]       ; one pixel down
        dec  cx
        jmp  .step
.still_air:
        clc
.done:
        popa
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; EnemiesOverlap(ptrA, ptrB)
; Purpose : Do the hitboxes of two records overlap? A box is the 16 x 16 body
;           shrunk to ENEMY_HB_X/Y/W/H (12 x 14, so brushing past does not count).
; Inputs  : [bp+6] = record A   [bp+4] = record B
; Outputs : CF = 1 overlap        Changes : flags only
; ----------------------------------------------------------------------------
EnemiesOverlap:
        push bp
        mov  bp, sp
        push ax
        push bx
        push si
        push di
        mov  si, [bp+6]
        mov  di, [bp+4]
        mov  ax, [si+EN_X]
        add  ax, ENEMY_HB_X
        push ax
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        add  bx, ENEMY_HB_Y
        push bx
        push word ENEMY_HB_W
        push word ENEMY_HB_H
        mov  ax, [di+EN_X]
        add  ax, ENEMY_HB_X
        push ax
        mov  bl, [di+EN_Y+1]
        xor  bh, bh
        add  bx, ENEMY_HB_Y
        push bx
        push word ENEMY_HB_W
        push word ENEMY_HB_H
        call RectOverlap
        pop  di
        pop  si
        pop  bx
        pop  ax
        pop  bp
        ret  4
