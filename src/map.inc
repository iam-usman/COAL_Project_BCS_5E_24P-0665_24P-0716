; ============================================================================
;  map.inc  -  Level map and tile drawing                          (Module 3)
;
;  The level lives in two byte tables of MAP_SIZE (720) bytes, one byte per tile,
;  row after row:  offset = row * 60 + column
;    map_orig : the original, never changed after start (level.inc)
;    map_work : the working copy that gameplay changes (data.inc)
;  ResetMap restores the working copy with a single REP MOVSW.
;
;  Calling convention: see the header of video.inc.
; ============================================================================


; ----------------------------------------------------------------------------
; DecodeHex(address, count)
; Purpose : level.inc and art.inc are written as readable text ('.' and the hex
;           digits 0-9, A-F). This converts 'count' characters at 'address'
;           IN PLACE into the numbers they stand for ('.' -> 0, '7' -> 7,
;           'C' -> 12). Call it ONCE per block at program start; a second
;           call would convert the numbers again and ruin them.
; Inputs  : [bp+6] = address of the first character   [bp+4] = number of bytes
; Outputs : the block now holds numbers 0..15
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
DecodeHex:
        push bp
        mov  bp, sp
        push ax
        push cx
        push si
        push di
        push es
        push ds
        pop  es                     ; ES = DS so STOSB writes back into our data
        mov  si, [bp+6]
        mov  di, si
        mov  cx, [bp+4]
        cld
.next:
        lodsb                       ; al = text character
        cmp  al, '.'
        jne  .not_dot
        xor  al, al                 ; '.' means 0
        jmp  .store
.not_dot:
        sub  al, '0'                ; '0'..'9' -> 0..9
        cmp  al, 9
        jbe  .store
        sub  al, 7                  ; 'A'..'F' ('A'-'0' = 17) -> 10..15
.store:
        stosb
        dec  cx
        jnz  .next
        pop  es
        pop  di
        pop  si
        pop  cx
        pop  ax
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; ResetMap
; Purpose : Copies the original map over the working map (all blocks, bricks
;           and coins come back). One block-move instruction: REP MOVSW.
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
ResetMap:
        push cx
        push si
        push di
        push es
        push ds
        pop  es                     ; ES = DS (both tables are in our segment)
        mov  si, map_orig
        mov  di, map_work
        mov  cx, MAP_SIZE/2         ; 360 words = 720 bytes
        cld
        rep  movsw
        pop  es
        pop  di
        pop  si
        pop  cx
        ret


; ----------------------------------------------------------------------------
; GetTile(px, py)
; Purpose : Converts a WORLD pixel position to the tile code stored there in
;           the working map. column = px / 16, row = py / 16 (shifts) and
;           offset = row*60 + column, where row*60 = row*64 - row*4.
;           Outside the level: left/right of it counts as solid ground (an
;           invisible wall); above or below it counts as sky (a pit).
; Inputs  : [bp+6] = px (signed)   [bp+4] = py (signed)
; Outputs : AX = tile code (AH = 0)
; Changes : AX (the result) and flags only
; ----------------------------------------------------------------------------
GetTile:
        push bp
        mov  bp, sp
        push bx
        push cx
        mov  ax, [bp+6]             ; ax = px
        mov  bx, [bp+4]             ; bx = py
        test ax, ax
        js   .wall                  ; left of the level
        cmp  ax, LEVEL_W_PX
        jge  .wall                  ; right of the level
        test bx, bx
        js   .open                  ; above the map
        cmp  bx, MAP_ROWS*TILE_SIZE
        jge  .open                  ; below the map
        shr  ax, 4                  ; column
        shr  bx, 4                  ; row
        mov  cx, bx
        shl  bx, 6                  ; row * 64
        shl  cx, 2                  ; row * 4
        sub  bx, cx                 ; row * 60
        add  bx, ax                 ; + column = offset into the map
        mov  al, [map_work+bx]      ; based-indexed access: label + BX
        xor  ah, ah
        jmp  .done
.wall:
        mov  ax, TILE_GROUND
        jmp  .done
.open:
        xor  ax, ax
.done:
        pop  cx
        pop  bx
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; SetTile(px, py, tile)
; Purpose : Writes a tile code into the WORKING map at a world pixel position
;           (used when a block is hit or a coin is taken). A position outside
;           the level is ignored.
; Inputs  : [bp+8] = px   [bp+6] = py   [bp+4] = tile code (low byte)
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
SetTile:
        push bp
        mov  bp, sp
        push ax
        push bx
        push cx
        mov  ax, [bp+8]             ; ax = px
        mov  bx, [bp+6]             ; bx = py
        cmp  ax, LEVEL_W_PX
        jae  .done                  ; unsigned compare also rejects negatives
        cmp  bx, MAP_ROWS*TILE_SIZE
        jae  .done
        shr  ax, 4
        shr  bx, 4
        mov  cx, bx
        shl  bx, 6
        shl  cx, 2
        sub  bx, cx                 ; row * 60
        add  bx, ax
        mov  al, [bp+4]
        mov  [map_work+bx], al
.done:
        pop  cx
        pop  bx
        pop  ax
        pop  bp
        ret  6


; ----------------------------------------------------------------------------
; DrawTile(x, y, tile)
; Purpose : Copies one 16 x 16 tile bitmap into the frame buffer at screen
;           position (x, y). Tile 0 (sky) draws nothing. The tile may hang
;           over any screen edge: the hidden part is clipped away. This is
;           what makes the half-visible first and last column of a scrolling
;           map work.
;           Registers inside:  SI = bitmap pointer, DI = screen offset,
;           CX = pixels per row, DX = rows, BX = bitmap bytes to skip per row,
;           AX = screen bytes to skip per row.
; Inputs  : [bp+8] = x (signed)   [bp+6] = y (signed)   [bp+4] = tile code
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
DrawTile:
        push bp
        mov  bp, sp
        pusha
        push es
        mov  ax, [bp+4]             ; ax = tile code
        test ax, ax
        jz   .done                  ; sky: nothing to draw
        dec  ax                     ; bitmaps start at tile code 1
        shl  ax, 8                  ; * 256 bytes per bitmap
        add  ax, tile_art
        mov  si, ax                 ; si -> first pixel of the bitmap
        mov  ax, [bp+8]             ; ax = x (may be negative)
        mov  bx, [bp+6]             ; bx = y (may be negative)
        mov  cx, TILE_SIZE          ; pixels to copy per row
        mov  dx, TILE_SIZE          ; rows to copy
        ; ---- clip the left edge: skip the hidden bitmap columns ----
        test ax, ax
        jns  .left_ok
        add  cx, ax                 ; visible pixels = 16 + x
        sub  si, ax                 ; si += -x
        xor  ax, ax                 ; start at screen column 0
.left_ok:
        ; ---- clip the right edge ----
        mov  di, SCREEN_W
        sub  di, ax                 ; di = pixels left until the right edge
        cmp  cx, di
        jle  .right_ok
        mov  cx, di
.right_ok:
        test cx, cx
        jle  .done                  ; completely off screen
        ; ---- clip the top edge: skip the hidden bitmap rows ----
        test bx, bx
        jns  .top_ok
        add  dx, bx                 ; visible rows = 16 + y
        mov  di, bx
        neg  di
        shl  di, 4                  ; hidden rows * 16 bytes
        add  si, di
        xor  bx, bx
.top_ok:
        ; ---- clip the bottom edge ----
        mov  di, SCREEN_H
        sub  di, bx
        cmp  dx, di
        jle  .bottom_ok
        mov  dx, di
.bottom_ok:
        test dx, dx
        jle  .done
        ; ---- screen offset = y*320 + x ----
        mov  di, bx
        shl  di, 8
        shl  bx, 6
        add  di, bx
        add  di, ax
        mov  bx, TILE_SIZE
        sub  bx, cx                 ; bitmap bytes to skip after each row
        mov  ax, SCREEN_W
        sub  ax, cx                 ; screen bytes to skip after each row
        mov  es, [fb_seg]
        cld
.row:
        push cx
        rep  movsb                  ; one row: DS:SI (bitmap) -> ES:DI (buffer)
        pop  cx
        add  si, bx
        add  di, ax
        dec  dx
        jnz  .row
.done:
        pop  es
        popa
        pop  bp
        ret  6


; ----------------------------------------------------------------------------
; DrawMap(camera_x)
; Purpose : Draws the visible part of the working map into the frame buffer.
;           The first column is camera_x / 16 and it starts at screen x =
;           -(camera_x mod 16), so the picture scrolls one pixel at a time.
;           21 columns are drawn (20 visible + 1 partial). Row 0 is the HUD
;           strip and is not drawn here.
;           Registers inside:  BX = map column, DX = screen x of that column,
;           CX = columns left, SI = map row.
; Inputs  : [bp+4] = camera_x (0 .. 640)
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
DrawMap:
        push bp
        mov  bp, sp
        pusha
        mov  ax, [bp+4]
        mov  bx, ax
        shr  bx, 4                  ; bx = first map column = camera_x / 16
        and  ax, 15                 ; camera_x mod 16
        neg  ax
        mov  dx, ax                 ; dx = screen x of the first column (<= 0)
        mov  cx, VIEW_COLS+1        ; 21 columns
.column:
        cmp  bx, MAP_COLS
        jge  .done                  ; ran past the end of the level
        push cx                     ; keep the column counter
        mov  si, 1                  ; start at row 1 (row 0 = HUD)
.row:
        mov  ax, si
        shl  ax, 6                  ; row * 64
        mov  di, si
        shl  di, 2                  ; row * 4
        sub  ax, di                 ; row * 60
        add  ax, bx                 ; + column
        mov  di, ax
        mov  al, [map_work+di]      ; tile code
        test al, al
        jz   .skip                  ; sky needs no drawing
        xor  ah, ah
        mov  di, ax                 ; di = tile code
        push dx                     ; x
        mov  ax, si
        shl  ax, 4
        push ax                     ; y = row * 16
        push di                     ; tile code
        call DrawTile
.skip:
        inc  si
        cmp  si, MAP_ROWS
        jl   .row
        pop  cx
        add  dx, TILE_SIZE          ; next column on the screen
        inc  bx                     ; next column in the map
        dec  cx
        jnz  .column
.done:
        popa
        pop  bp
        ret  2
