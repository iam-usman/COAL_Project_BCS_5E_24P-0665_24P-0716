; ============================================================================
;  items.inc  -  Mushrooms, coin pops and block bumps                  (Module 12)
;
;  item_table = MAX_ITEMS records of ENEMY_SIZE bytes, SAME layout as the enemy
;  records (EN_* offsets), so BodyMoveX / BodyMoveY move mushrooms too.
;    IT_MUSH    state 1; moves right at MUSH_SPD, gravity, turns at walls,
;               disappears when y >= PIT_Y or when it is more than a tile left
;               of the screen. Collected on overlap (CollectMushrooms).
;    IT_COINPOP EN_X/EN_Y = picture position; rises COIN_POP_SPEED px per frame
;               for COIN_POP_FRAMES frames (EN_TIMER counts down), then freed.
;    IT_BUMP    EN_X/EN_Y = tile cell, EN_STATE = tile code to draw, EN_TIMER
;               counts down from BUMP_FRAMES; the tile is drawn bump_offsets[timer]
;               pixels higher (the map is untouched, the cell is first painted sky).
;  At least 2 mushrooms can exist at once (MAX_ITEMS = 8 records are shared).
; ============================================================================


; ----------------------------------------------------------------------------
; NewItem(type)
; Purpose : Finds a free record in item_table (type = IT_NONE), clears its 12
;           bytes and sets its type.
; Inputs  : [bp+4] = item type
; Outputs : CF = 1 and AX = record address;  CF = 0 table full (AX undefined)
; Changes : AX and flags only
; ----------------------------------------------------------------------------
NewItem:
        push bp
        mov  bp, sp
        push cx
        push si
        mov  si, item_table
        mov  cx, MAX_ITEMS
.find:
        cmp  byte [si+EN_TYPE], IT_NONE
        je   .found
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .find
        clc
        jmp  .done
.found:
        mov  word [si+0], 0
        mov  word [si+2], 0
        mov  word [si+4], 0
        mov  word [si+6], 0
        mov  word [si+8], 0
        mov  word [si+10], 0
        mov  al, [bp+4]
        mov  [si+EN_TYPE], al
        mov  ax, si
        stc
.done:
        pop  si
        pop  cx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; InitItems
; Purpose : Clears the whole item table (call at every level start / restart).
; Inputs  : none        Outputs : item_table        Changes : no registers
; ----------------------------------------------------------------------------
InitItems:
        pusha
        push es
        push ds
        pop  es
        cld
        mov  di, item_table
        mov  cx, MAX_ITEMS*ENEMY_SIZE/2
        xor  ax, ax
        rep  stosw
        pop  es
        popa
        ret


; ----------------------------------------------------------------------------
; UpdateItems      (frame order step 4, item part)
; Purpose : One frame for every used item record (see the top of the file).
; Inputs  : item_table, camera_x        Outputs : item_table
; Changes : no registers
; ----------------------------------------------------------------------------
UpdateItems:
        pusha
        mov  si, item_table
        mov  cx, MAX_ITEMS
.loop:
        mov  al, [si+EN_TYPE]
        cmp  al, IT_MUSH
        je   .mush
        cmp  al, IT_COINPOP
        je   .pop
        cmp  al, IT_BUMP
        je   .bump
        jmp  .next
.mush:
        push si
        push word 0                 ; no ledge guard
        call BodyMoveX              ; a wall turns it around
        push si
        call BodyMoveY
        cmp  byte [si+EN_Y+1], PIT_Y
        jae  .remove                ; fell into a pit
        mov  ax, [si+EN_X]
        sub  ax, [camera_x]
        cmp  ax, -TILE_SIZE
        jl   .remove                ; left the screen on the left
        jmp  .next
.pop:
        sub  byte [si+EN_Y+1], COIN_POP_SPEED
        dec  byte [si+EN_TIMER]
        jnz  .next
        jmp  .remove
.bump:
        dec  byte [si+EN_TIMER]
        jnz  .next
.remove:
        mov  byte [si+EN_TYPE], IT_NONE
.next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .loop
        popa
        ret


; ----------------------------------------------------------------------------
; DrawItems      (frame order step 9, after the map, before the enemies)
; Purpose : Draws mushrooms (spr_mushroom), rising coins (the coin tile) and
;           bumping tiles. Only items with -16 < screen_x < 320 are drawn.
;           Registers inside: SI = record, AX = screen x, BX = y, CX = counter.
; Inputs  : item_table, camera_x        Changes : no registers
; ----------------------------------------------------------------------------
DrawItems:
        pusha
        mov  si, item_table
        mov  cx, MAX_ITEMS
.loop:
        cmp  byte [si+EN_TYPE], IT_NONE
        je   .next
        mov  ax, [si+EN_X]
        sub  ax, [camera_x]
        cmp  ax, -TILE_SIZE
        jle  .next
        cmp  ax, SCREEN_W
        jge  .next
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        cmp  byte [si+EN_TYPE], IT_MUSH
        je   .d_mush
        cmp  byte [si+EN_TYPE], IT_COINPOP
        je   .d_coin
        ; ---- bump: paint the cell sky, draw the tile a little higher ----
        push ax
        push bx
        push word TILE_SIZE
        push word TILE_SIZE
        push word C_SKY
        call FillRect
        mov  dl, [si+EN_TIMER]
        xor  dh, dh
        mov  di, dx
        mov  dl, [bump_offsets+di]
        sub  bx, dx                 ; raise by the offset
        push ax
        push bx
        mov  dl, [si+EN_STATE]
        xor  dh, dh
        push dx                     ; tile code
        call DrawTile
        jmp  .next
.d_mush:
        push ax
        push bx
        push word spr_mushroom
        push word 0
        call DrawSprite
        jmp  .next
.d_coin:
        push ax
        push bx
        push word TILE_COIN
        call DrawTile
.next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .loop
        popa
        ret


; ----------------------------------------------------------------------------
; CollectMushrooms      (frame order step 5, items)
; Purpose : Mario's hitbox overlaps a mushroom (16 x 16) -> GrowHero. If it
;           worked (or he already was Super): +1000, the mushroom is removed.
;           If there is no room above his head the mushroom stays.
;           Registers inside: SI = record, DI = records left (HeroBox uses CX).
; Inputs  : item_table, hero variables        Changes : no registers
; ----------------------------------------------------------------------------
CollectMushrooms:
        pusha
        cmp  byte [hero_dead], 0
        jne  .done
        mov  si, item_table
        mov  di, MAX_ITEMS
.loop:
        cmp  byte [si+EN_TYPE], IT_MUSH
        jne  .next
        call HeroBox
        push ax
        push bx
        push cx
        push dx
        push word [si+EN_X]
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        push bx
        push word TILE_SIZE
        push word TILE_SIZE
        call RectOverlap
        jnc  .next
        call GrowHero
        jnc  .next                  ; no room to grow: leave it
        push word SCORE_MUSH
        push word 0
        call AddScore
        mov  byte [si+EN_TYPE], IT_NONE
.next:
        add  si, ENEMY_SIZE
        dec  di
        jnz  .loop
.done:
        popa
        ret


; ---- data used only by this module ----------------------------------------
; Bump height in pixels, indexed by the frames left (EN_TIMER = 6..1)
bump_offsets    db 0, 1, 2, 4, 5, 4, 2
