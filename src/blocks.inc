; ============================================================================
;  blocks.inc  -  Blocks, free coins and the flag pole                (Module 12)
;
;  HitBlock is called by HeroMoveY (hero.inc) at the moment Mario's head stops
;  under a solid tile. If his head touches two solid tiles, HeroRowBlocked
;  already reports the tile under the horizontal centre of the head; if only
;  one of the two is solid, that one is reported.
;  All map changes go to map_work with SetTile, so ResetMap restores them.
; ============================================================================


; ----------------------------------------------------------------------------
; StartBump(tx, ty, tile)
; Purpose : Starts a bump animation (IT_BUMP): for BUMP_FRAMES frames the tile
;           at the world position (tx, ty) is drawn a few pixels higher
;           (offsets in bump_offsets, see items.inc). state = tile code to draw.
;           If the item table is full the animation is simply skipped.
; Inputs  : [bp+8] = tile x   [bp+6] = tile y   [bp+4] = tile code
; Changes : no registers
; ----------------------------------------------------------------------------
StartBump:
        push bp
        mov  bp, sp
        pusha
        push word IT_BUMP
        call NewItem
        jnc  .done
        mov  si, ax
        mov  ax, [bp+8]
        mov  [si+EN_X], ax
        mov  ax, [bp+6]
        mov  [si+EN_Y+1], al        ; whole pixel row (fraction stays 0)
        mov  al, [bp+4]
        mov  [si+EN_STATE], al
        mov  byte [si+EN_TIMER], BUMP_FRAMES
.done:
        popa
        pop  bp
        ret  6


; ----------------------------------------------------------------------------
; StartCoinPop(x, y)
; Purpose : Starts the coin-pop animation (IT_COINPOP): a coin picture that
;           rises COIN_POP_SPEED pixels per frame for COIN_POP_FRAMES frames.
; Inputs  : [bp+6] = x   [bp+4] = y of the coin (the cell above the block)
; Changes : no registers
; ----------------------------------------------------------------------------
StartCoinPop:
        push bp
        mov  bp, sp
        pusha
        push word IT_COINPOP
        call NewItem
        jnc  .done
        mov  si, ax
        mov  ax, [bp+6]
        mov  [si+EN_X], ax
        mov  ax, [bp+4]
        mov  [si+EN_Y+1], al
        mov  byte [si+EN_TIMER], COIN_POP_FRAMES
.done:
        popa
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; HitBlock(px, py)          (replaces the stub in collision.inc)
; Purpose : Mario's head hit the solid tile that contains the world pixel
;           (px, py). By tile type:
;             TILE_BRICK   Super: tile -> sky, +50.  Small: only a bump.
;             TILE_Q_COIN  tile -> TILE_EMPTY, +200, coins + 1 (100th coin = life),
;                          coin-pop animation, bump.
;             TILE_Q_MUSH  a mushroom appears on top of the block (needs a free
;                          item record; if there is none the block stays "?"),
;                          tile -> TILE_EMPTY, bump.
;             anything else (empty block, ground ...): nothing.
;           Registers inside: BX = tile x, DX = tile y (top-left of the tile).
; Inputs  : [bp+6] = px   [bp+4] = py (world pixels)
; Outputs : map_work, score, coins, item table        Changes : no registers
; ----------------------------------------------------------------------------
HitBlock:
        push bp
        mov  bp, sp
        pusha
        push word [bp+6]
        push word [bp+4]
        call GetTile                ; AX = tile code
        mov  bx, [bp+6]
        and  bx, 0FFF0h             ; BX = left edge of the tile
        mov  dx, [bp+4]
        and  dx, 0FFF0h             ; DX = top edge of the tile
        cmp  ax, TILE_BRICK
        je   .brick
        cmp  ax, TILE_Q_COIN
        je   .q_coin
        cmp  ax, TILE_Q_MUSH
        je   .q_mush
        jmp  .done
.brick:
        cmp  byte [hero_hp], 2
        jb   .small
        push bx                     ; Super: the brick breaks
        push dx
        push word TILE_SKY
        call SetTile
        push word SCORE_BRICK
        push word 0
        call AddScore
        jmp  .done
.small:
        push bx                     ; Small: no points, only a little bump
        push dx
        push word TILE_BRICK
        call StartBump
        jmp  .done
.q_coin:
        push bx
        push dx
        push word TILE_EMPTY
        call SetTile
        push word SCORE_COIN
        push word 0
        call AddScore
        call AddCoin
        mov  ax, dx
        sub  ax, TILE_SIZE          ; the coin starts in the cell above the block
        push bx
        push ax
        call StartCoinPop
        push bx
        push dx
        push word TILE_EMPTY
        call StartBump
        jmp  .done
.q_mush:
        push word IT_MUSH
        call NewItem
        jnc  .done                  ; no free record: leave the block alone
        mov  si, ax
        mov  [si+EN_X], bx
        mov  ax, dx
        sub  ax, TILE_SIZE          ; ON TOP of the block
        mov  [si+EN_Y+1], al
        mov  byte [si+EN_STATE], 1
        mov  word [si+EN_VX], MUSH_SPD      ; moves right
        push bx
        push dx
        push word TILE_EMPTY
        call SetTile
        push bx
        push dx
        push word TILE_EMPTY
        call StartBump
.done:
        popa
        pop  bp
        ret  4


; ----------------------------------------------------------------------------
; HeroTouchesTile(tile)
; Purpose : Does Mario's hitbox cover a tile of the given code? The hitbox is
;           sampled at its left and right side on every 16th row and on its
;           bottom row (12 pixels wide < 16, so two columns are enough).
; Inputs  : [bp+4] = tile code
; Outputs : CF = 1 found: AX = px, BX = py of the first sample inside such a tile
;           CF = 0 none (AX, BX undefined)
; Changes : AX, BX and flags only
; ----------------------------------------------------------------------------
HeroTouchesTile:
        push bp
        mov  bp, sp
        push cx
        push dx
        push si
        push di
        call HeroBox                ; AX = left, BX = top, CX = w, DX = h
        mov  si, ax                 ; SI = left column
        mov  di, ax
        add  di, cx
        dec  di                     ; DI = right column
        add  dx, bx
        dec  dx                     ; DX = bottom row
.row:
        push si
        push bx
        call GetTile
        cmp  ax, [bp+4]
        je   .found_left
        push di
        push bx
        call GetTile
        cmp  ax, [bp+4]
        je   .found_right
        cmp  bx, dx
        jge  .none                  ; the bottom row was the last one
        add  bx, TILE_SIZE
        cmp  bx, dx
        jle  .row
        mov  bx, dx                 ; last step: exactly the bottom row
        jmp  .row
.found_left:
        mov  ax, si
        stc
        jmp  .done
.found_right:
        mov  ax, di
        stc
        jmp  .done
.none:
        clc
.done:
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; CollectCoins      (frame order step 5, items)
; Purpose : Free coins (TILE_COIN) that Mario's hitbox covers: tile -> sky,
;           +200, coins + 1. Repeats until no coin tile is touched any more.
; Inputs  : hero variables, map_work        Changes : no registers
; ----------------------------------------------------------------------------
CollectCoins:
        pusha
.again:
        push word TILE_COIN
        call HeroTouchesTile
        jnc  .done
        push ax                     ; px, py of the coin tile
        push bx
        push word TILE_SKY
        call SetTile
        push word SCORE_COIN
        push word 0
        call AddScore
        call AddCoin
        jmp  .again
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; FlagPoints(row)
; Purpose : Points for touching the pole, by the map row of Mario's bottom
;           edge: rows 2-3 -> 5000, row 4 -> 2000, row 5 -> 800,
;           rows 6-7 -> 400, row 8 -> 100 (rows outside 2..8 are clamped).
; Inputs  : [bp+4] = row
; Outputs : AX = points (fits in a word)        Changes : AX only
; ----------------------------------------------------------------------------
FlagPoints:
        push bp
        mov  bp, sp
        push bx
        mov  bx, [bp+4]
        sub  bx, 2
        jns  .low_ok
        xor  bx, bx
.low_ok:
        cmp  bx, 6
        jbe  .high_ok
        mov  bx, 6
.high_ok:
        shl  bx, 1
        mov  ax, [flag_points+bx]
        pop  bx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; CheckFlag      (called from CheckHeroFlags, frame order step 7)
; Purpose : When Mario's hitbox covers a TILE_FLAG tile for the first time:
;           level_won := 1, flag_row := row of his bottom edge ((feet-1)/16),
;           and the points from FlagPoints are added. No sequence starts here.
; Inputs  : hero variables, level_won        Outputs : level_won, flag_row, score
; Changes : no registers
; ----------------------------------------------------------------------------
CheckFlag:
        pusha
        cmp  byte [level_won], 0
        jne  .done                  ; points only once
        push word TILE_FLAG
        call HeroTouchesTile
        jnc  .done
        mov  byte [level_won], 1
        call HeroFeetPx
        dec  ax                     ; the lowest pixel row of the body
        shr  ax, 4                  ; -> map row
        mov  [flag_row], al
        push ax
        call FlagPoints
        push ax
        push word 0
        call AddScore
.done:
        popa
        ret


; ---- data used only by this module ----------------------------------------
; Flag points for the bottom-edge rows 2,3,4,5,6,7,8
flag_points     dw 5000, 5000, 2000, 800, 400, 400, 100
