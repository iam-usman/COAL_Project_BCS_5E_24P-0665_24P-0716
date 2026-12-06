; ============================================================================
;  collision.inc  -  Tile collision, movement step by step, RectOverlap
;                                                                  (Module 10)
;
;  SOLID TILES: codes 1..10 (ground, brick, ? blocks, used block, pipes,
;  stairs). Sky (0), coin (11) and flag (12) can be walked through.
;  GetTile already treats everything left/right of the level as solid wall and
;  everything above/below it as sky, so the level ends need no special code.
;
;  HOW MARIO MOVES (the algorithm, used by HeroMoveX and HeroMoveY)
;    The speed (8.8) is added to the position; the number of WHOLE pixels this
;    changes is how far he wants to go this tick (at most 6 pixels).
;    He then moves ONE PIXEL AT A TIME. Before each pixel step the pixels he
;    is about to enter are tested; if one is solid he stops right there:
;      X first, then Y (the two directions are never mixed in one test).
;      moving right : the column just right of the hitbox, every body row
;      moving left  : the column just left of the hitbox (and the left screen
;                     edge: his hitbox may not go left of camera_x)
;      moving down  : the row just below the feet, at the left and right foot
;      moving up    : the row just above the head, at the left and right side
;    Because the pixels are walked one by one, "snapping" is automatic: after
;    landing the feet are exactly on the tile top, next to a wall the hitbox
;    touches the wall, and there is no way to jump through a thin tile.
;    The body of a Super hero (32 high) is tested at every 16 pixels plus the
;    bottom row, so no tile row between head and feet is ever skipped.
;    The hitbox is 12 wide (< 16), so two probe columns (left and right side)
;    always see every tile it touches.
; ============================================================================


; ----------------------------------------------------------------------------
; TileSolid(px, py)
; Purpose : Asks whether the tile at a WORLD pixel position is solid.
;           Uses GetTile; solid = tile code 1..10. Trick: DEC makes codes
;           1..10 into 0..9, and 0 into 65535; then "CMP AX, 10" sets the
;           carry flag exactly when AX < 10 (unsigned), i.e. for codes 1..10.
; Inputs  : [bp+6] = px (signed)   [bp+4] = py (signed)
; Outputs : CF = 1 solid, CF = 0 free
; Changes : flags only
; Stack   : push bp, push ax ... pop ax, pop bp (POP does not change flags).
; ----------------------------------------------------------------------------
TileSolid:
        push bp
        mov  bp, sp
        push ax
        push word [bp+6]
        push word [bp+4]
        call GetTile                ; AX = tile code
        dec  ax
        cmp  ax, TILE_STAIR         ; TILE_STAIR = 10, the last solid code
        pop  ax
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; HeroColumnBlocked(px)
; Purpose : Is any part of a vertical line through Mario's body, at world
;           column px, inside a solid tile? Samples every 16 pixels from the
;           top of the body, then once more at the bottom row (feet - 1).
;           Used for the column just beside the hitbox when moving sideways.
;           Registers inside:  BX = bottom row, CX = row being tested.
; Inputs  : [bp+4] = px (signed)
; Outputs : CF = 1 blocked, CF = 0 free
; Changes : flags only
; Stack   : 3 pushes at the top, 3 pops at .done (POP keeps the flags).
; ----------------------------------------------------------------------------
HeroColumnBlocked:
        push bp
        mov  bp, sp
        push ax
        push bx
        push cx
        call HeroFeetPx
        mov  bx, ax
        dec  bx                     ; BX = bottom row of the body = feet - 1
        call HeroHeight
        mov  cx, bx
        sub  cx, ax
        inc  cx                     ; CX = top row of the body = feet - height
.next:
        push word [bp+4]            ; px
        push cx                     ; py = this sample row
        call TileSolid
        jc   .done                  ; solid: CF = 1
        add  cx, TILE_SIZE          ; 16 pixels further down
        cmp  cx, bx                 ; BX = bottom row
        jl   .next                  ; (signed: the top row may be negative)
        push word [bp+4]
        push bx                     ; last sample: the bottom row
        call TileSolid
.done:
        pop  cx
        pop  bx
        pop  ax
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; HeroRowBlocked(py)
; Purpose : Is the world row py solid under Mario's left or right side
;           (hitbox left and right pixel column)? Used for the row just below
;           the feet (landing / standing) and just above the head (ceiling).
;           If both sides are solid the tile under the hero's MIDDLE is the
;           one reported, otherwise the side that is solid.
;           Registers inside:  SI = left column, DI = right column.
; Inputs  : [bp+4] = py (signed)
; Outputs : CF = 1 blocked and AX = world x of a pixel inside the tile that
;           blocks (for HitBlock);  CF = 0 free, AX is garbage
; Changes : AX, flags
; Stack   : push bp, si, di at the top; pop di, si, bp at .done (POP keeps the flags).
; ----------------------------------------------------------------------------
HeroRowBlocked:
        push bp
        mov  bp, sp
        push si
        push di
        mov  si, [hero_x]
        add  si, HB_OFF             ; SI = left pixel column of the hitbox
        mov  di, si
        add  di, HB_W-1             ; DI = right pixel column of the hitbox
        push si
        push word [bp+4]
        call TileSolid
        jc   .left_solid
        push di                     ; left side free: look at the right side
        push word [bp+4]
        call TileSolid
        jnc  .free
        mov  ax, di                 ; only the right side is solid
        jmp  .hit
.left_solid:
        push di
        push word [bp+4]
        call TileSolid
        jc   .both
        mov  ax, si                 ; only the left side is solid
        jmp  .hit
.both:
        mov  ax, [hero_x]
        add  ax, HB_CENTRE          ; both solid: the tile under the middle
.hit:
        stc
        jmp  .done
.free:
        clc
.done:
        pop  di
        pop  si
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; HeroMoveX
; Purpose : Moves Mario horizontally by hero_vx, one pixel at a time, as far
;           as the tiles allow (see the algorithm at the top of this file).
;           1. add the low byte of hero_vx to the fraction hero_xf; the carry
;              out of that addition belongs to the pixel part.
;           2. whole pixels to move = high byte of hero_vx (sign extended with
;              CBW) + carry. This is a signed number: negative = left.
;           3. step: test the column just beside the hitbox; free -> change
;              hero_x by 1, blocked -> hero_vx := 0, hero_xf := 0, stop.
;           Going left also stops when the hitbox would leave the screen
;           (left edge of the hitbox < camera_x), so Mario cannot walk back
;           out of the picture.
;           Registers inside:  CX = pixels still to go (signed), AX = scratch.
; Inputs  : hero_x, hero_xf, hero_vx, camera_x
; Outputs : hero_x, hero_xf, hero_vx
; Changes : no registers (flags only)
; Stack   : PUSHA at the top, POPA at .done; each HeroColumnBlocked call pops
;           its own input.
; ----------------------------------------------------------------------------
HeroMoveX:
        pusha
        mov  ax, [hero_vx]
        add  [hero_xf], al          ; fraction part; CF = carry into whole pixels
        mov  al, ah                 ; (MOV and CBW do not change CF)
        cbw                         ; AX = signed whole-pixel part of the speed
        adc  ax, 0                  ; + the carry
        mov  cx, ax                 ; CX = pixels to move this tick
.again:
        test cx, cx
        jz   .done                  ; nothing (more) to move
        js   .left
        mov  ax, [hero_x]           ; ---- one pixel right ----
        add  ax, HB_OFF+HB_W        ; first column right of the hitbox
        push ax
        call HeroColumnBlocked
        jc   .blocked
        inc  word [hero_x]
        dec  cx
        jmp  .again
.left:
        mov  ax, [hero_x]           ; ---- one pixel left ----
        add  ax, HB_OFF-1           ; first column left of the hitbox
        cmp  ax, [camera_x]
        jl   .blocked               ; would leave the screen (signed compare)
        push ax
        call HeroColumnBlocked
        jc   .blocked
        dec  word [hero_x]
        inc  cx
        jmp  .again
.blocked:
        mov  word [hero_vx], 0      ; Mario hit something: stop
        mov  byte [hero_xf], 0
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; HeroMoveY
; Purpose : Moves Mario vertically by hero_vy, one pixel at a time, as far as
;           the tiles allow. hero_feet_y is an unsigned 8.8 number:
;           1. new = old + hero_vy; the fraction (low byte) is stored at once,
;           2. whole pixels to move = new high byte - old high byte (as a
;              signed byte, it is never more than 6 in size),
;           3. step down: row below the feet solid? -> LANDED: hero_vy := 0 and
;              the feet fraction := 0, so the feet are exactly on the tile
;              top. Otherwise feet + 1.
;              step up: row above the head solid? -> BUMP: hero_vy := 0 and
;              HitBlock(x, y) is called with a pixel inside the tile that was
;              hit. Otherwise feet - 1.
;           hero_on_ground itself is set afterwards by HeroGroundProbe.
;           Registers inside:  CX = pixels to go (signed), BX = row above the
;           head, DX = old feet value, AX = scratch.
; Inputs  : hero_feet_y, hero_vy, hero_hp, hero_x
; Outputs : hero_feet_y, hero_vy; HitBlock called on a ceiling hit
; Changes : no registers (flags only)
; Stack   : PUSHA at the top, POPA at .done; HeroRowBlocked pops its input;
;           the bump pushes 2 words that HitBlock removes with RET 4.
; ----------------------------------------------------------------------------
HeroMoveY:
        pusha
        mov  ax, [hero_feet_y]
        mov  dx, ax                 ; DX = old value
        add  ax, [hero_vy]          ; AX = new value (stays inside 0..65535)
        mov  [hero_feet_y], al      ; keep the new fraction (low byte only)
        sub  ah, dh                 ; AH = new pixel row - old pixel row
        mov  al, ah
        cbw                         ; AX = signed number of pixels to move
        mov  cx, ax
.again:
        test cx, cx
        jz   .done
        js   .up
        call HeroFeetPx             ; ---- one pixel down ----
        push ax                     ; py = row just below the feet
        call HeroRowBlocked
        jc   .landed
        inc  byte [hero_feet_y+1]   ; feet one pixel lower
        dec  cx
        jmp  .again
.landed:
        mov  word [hero_vy], 0
        mov  byte [hero_feet_y], 0  ; feet exactly on the tile top
        jmp  .done
.up:
        call HeroFeetPx             ; ---- one pixel up ----
        mov  bx, ax
        call HeroHeight
        sub  bx, ax                 ; BX = top of the body
        dec  bx                     ; BX = row just above the head
        push bx
        call HeroRowBlocked
        jc   .bump
        dec  byte [hero_feet_y+1]   ; feet one pixel higher
        inc  cx
        jmp  .again
.bump:
        mov  word [hero_vy], 0      ; head hit a tile: stop rising
        push ax                     ; px inside the tile that was hit
        push bx                     ; py inside the tile that was hit
        call HitBlock
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; RectOverlap(x1, y1, w1, h1, x2, y2, w2, h2)
; Purpose : Do two rectangles overlap? Rectangle 1 has its top-left corner at
;           (x1, y1) and size w1 x h1, rectangle 2 likewise. They overlap when
;               x1 < x2+w2  and  x2 < x1+w1  and  y1 < y2+h2  and  y2 < y1+h1.
;           Touching edges do NOT overlap. All values are signed words;
;           widths and heights must be at least 1.
; Inputs  : [bp+18]=x1 [bp+16]=y1 [bp+14]=w1 [bp+12]=h1
;           [bp+10]=x2 [bp+8]=y2  [bp+6]=w2  [bp+4]=h2
; Outputs : CF = 1 overlap, CF = 0 no overlap
; Changes : flags only
; Stack   : push bp, push ax ... pop ax, pop bp; RET 16 drops the 8 inputs.
; ----------------------------------------------------------------------------
RectOverlap:
        push bp
        mov  bp, sp
        push ax
        mov  ax, [bp+10]
        add  ax, [bp+6]             ; x2 + w2
        cmp  [bp+18], ax
        jge  .no                    ; x1 >= x2+w2: rectangle 1 is right of 2
        mov  ax, [bp+18]
        add  ax, [bp+14]            ; x1 + w1
        cmp  [bp+10], ax
        jge  .no                    ; x2 >= x1+w1: rectangle 2 is right of 1
        mov  ax, [bp+8]
        add  ax, [bp+4]             ; y2 + h2
        cmp  [bp+16], ax
        jge  .no                    ; rectangle 1 is below 2
        mov  ax, [bp+16]
        add  ax, [bp+12]            ; y1 + h1
        cmp  [bp+8], ax
        jge  .no                    ; rectangle 2 is below 1
        stc                         ; all four tests passed: overlap
        jmp  .done
.no:
        clc
.done:
        pop  ax
        pop  bp
        ret  16
