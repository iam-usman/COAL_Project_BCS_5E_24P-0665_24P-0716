; ============================================================================
;  sprites.inc  -  DrawSprite and the sprite artwork                (Module 4)
;
;  A sprite is a 16 x 16 bitmap (or 16 x 32 if "tall"), one byte per pixel,
;  row after row. Palette index 0 means "transparent": that pixel is skipped
;  so the background shows through. Everything is drawn into the frame buffer.
;
;  Flags for DrawSprite (add them together):
;    SPR_MIRROR  draw the picture flipped left-to-right (character faces left)
;    SPR_TALL    the bitmap is 16 x 32 (Super hero) instead of 16 x 16
;    SPR_DITHER  draw only every second pixel (checkerboard) - used for blinking
; ============================================================================
SPR_MIRROR      equ 1
SPR_TALL        equ 2
SPR_DITHER      equ 4
SPRITE_ART_BYTES equ 10*256 + 512   ; ten 16x16 bitmaps + one 16x32 bitmap

; DRAWSPRITE x, y, address, flags   -> pushes the four inputs, calls DrawSprite
%macro DRAWSPRITE 4
        push word %1
        push word %2
        push word %3
        push word %4
        call DrawSprite
%endmacro

; Names for the local variables DrawSprite keeps on the stack (below BP)
SPL_ROWSRC      equ -20             ; address of the bitmap row now being drawn
SPL_C0          equ -22             ; first visible bitmap column (left clip)
SPL_MASK        equ -24             ; 1 = dither on, 0 = off
SPL_PAR         equ -26             ; checkerboard phase at the start of a row
SPL_NCOLS       equ -28             ; visible pixels per row

; ----------------------------------------------------------------------------
; DrawSprite(x, y, address, flags)
; Purpose : Draws one sprite with its top-left corner at screen (x, y). Parts
;           outside the screen are clipped away. Colour 0 is transparent.
;           The loops never use the direction flag, so interrupt handlers
;           cannot be upset by it.
;           Plan (registers inside):
;             work out the visible rows (r0..r0+nrows-1) and columns
;             (c0..c0+ncols-1), then for every visible row copy ncols pixels.
;             DX = rows left      BX = screen offset of this row's first pixel
;             DI = screen pointer SI = bitmap pointer    CX = pixels left
;             AL = pixel colour   AH = checkerboard phase (0 = draw, 1 = hide)
;             ES = frame buffer segment
; Inputs  : [bp+10] = x (signed)   [bp+8] = y (signed)
;           [bp+6]  = address of the bitmap (already decoded by DecodeHex)
;           [bp+4]  = flags
; Outputs : none        Changes : no registers (flags only)
; Stack   : push bp + pusha (8) + es = 10 words, then 5 words of locals;
;           all removed again at .done, then RET 8 drops the 4 inputs.
; ----------------------------------------------------------------------------
DrawSprite:
        push bp
        mov  bp, sp
        pusha
        push es
        sub  sp, 10                 ; room for the 5 local words

        ; ---- cx = height of this sprite (16, or 32 if tall) ----
        mov  cx, TILE_SIZE
        test byte [bp+4], SPR_TALL
        jz   .height_ok
        mov  cx, 2*TILE_SIZE
.height_ok:
        ; ---- throw away sprites that are completely off screen ----
        mov  ax, [bp+10]            ; ax = x
        cmp  ax, -TILE_SIZE
        jle  .done                  ; entirely left of the screen
        cmp  ax, SCREEN_W
        jge  .done                  ; entirely right of the screen
        mov  bx, [bp+8]             ; bx = y
        mov  si, cx
        neg  si                     ; si = -height
        cmp  bx, si
        jle  .done                  ; entirely above the screen
        cmp  bx, SCREEN_H
        jge  .done                  ; entirely below the screen

        ; ---- columns: c0 = first visible column, si = number of columns ----
        xor  di, di                 ; di = c0 = 0
        test ax, ax
        jns  .c0_ok
        mov  di, ax
        neg  di                     ; x < 0: hide the first -x columns
.c0_ok:
        mov  [bp+SPL_C0], di
        mov  si, SCREEN_W
        sub  si, ax                 ; si = pixels from x to the right edge
        cmp  si, TILE_SIZE
        jle  .c1_ok
        mov  si, TILE_SIZE          ; at most 16 columns
.c1_ok:
        sub  si, di                 ; si = visible columns
        jle  .done

        ; ---- rows: di = r0 = first visible row, dx = number of rows ----
        xor  di, di
        test bx, bx
        jns  .r0_ok
        mov  di, bx
        neg  di                     ; y < 0: hide the first -y rows
.r0_ok:
        mov  dx, SCREEN_H
        sub  dx, bx                 ; dx = rows from y to the bottom edge
        cmp  dx, cx
        jle  .r1_ok
        mov  dx, cx                 ; at most "height" rows
.r1_ok:
        sub  dx, di                 ; dx = visible rows
        jle  .done

        ; ---- bitmap address of the first visible row = address + r0*16 ----
        mov  ax, di
        shl  ax, 4
        add  ax, [bp+6]
        mov  [bp+SPL_ROWSRC], ax

        ; ---- screen offset of the first visible pixel = (y+r0)*320 + (x+c0) ----
        add  di, bx                 ; di = screen row (never negative now)
        mov  bx, di                 ; keep the row number for the phase below
        mov  ax, di
        shl  ax, 8                  ; row * 256
        shl  di, 6                  ; row * 64
        add  di, ax                 ; di = row * 320
        mov  ax, [bp+10]
        test ax, ax
        jns  .x_ok
        xor  ax, ax                 ; screen column starts at 0 if x < 0
.x_ok:
        add  di, ax                 ; di = offset of first visible pixel
        add  ax, bx                 ; column + row ...
        and  ax, 1                  ; ... its lowest bit = checkerboard phase

        ; ---- dither mask and phase (both 0 when dithering is off) ----
        mov  cx, [bp+4]
        shr  cx, 2
        and  cx, 1                  ; cx = 1 if SPR_DITHER was given
        mov  [bp+SPL_MASK], cx
        and  ax, cx
        mov  [bp+SPL_PAR], ax
        mov  [bp+SPL_NCOLS], si

        mov  es, [fb_seg]
        mov  bx, di                 ; bx = screen offset of the row start

.row:
        mov  si, [bp+SPL_ROWSRC]
        mov  di, bx
        mov  cx, [bp+SPL_NCOLS]
        mov  ah, [bp+SPL_PAR]
        test byte [bp+4], SPR_MIRROR
        jnz  .back_row

        ; ---- normal row: bitmap read left to right ----
        add  si, [bp+SPL_C0]
.fwd_pixel:
        mov  al, [si]
        inc  si
        test al, al
        jz   .fwd_next              ; colour 0 = transparent
        test ah, ah
        jnz  .fwd_next              ; dither: this pixel is hidden
        mov  [es:di], al
.fwd_next:
        xor  ah, [bp+SPL_MASK]      ; flip the phase (stays 0 if no dither)
        inc  di
        dec  cx
        jnz  .fwd_pixel
        jmp  .row_end

        ; ---- mirrored row: bitmap read right to left ----
.back_row:
        add  si, TILE_SIZE-1
        sub  si, [bp+SPL_C0]        ; si = last column minus the clipped ones
.back_pixel:
        mov  al, [si]
        dec  si
        test al, al
        jz   .back_next
        test ah, ah
        jnz  .back_next
        mov  [es:di], al
.back_next:
        xor  ah, [bp+SPL_MASK]
        inc  di
        dec  cx
        jnz  .back_pixel

.row_end:
        add  bx, SCREEN_W           ; next screen row
        add  word [bp+SPL_ROWSRC], TILE_SIZE   ; next bitmap row
        mov  al, [bp+SPL_PAR]
        xor  al, [bp+SPL_MASK]      ; phase flips from one row to the next
        mov  [bp+SPL_PAR], al
        dec  dx
        jnz  .row

.done:
        add  sp, 10                 ; drop the local variables
        pop  es
        popa
        pop  bp
        ret  8


; ============================================================================
;  Sprite artwork (original). One character per pixel = palette index as a
;  hex digit, '.' = 0 = transparent. Decoded ONCE at start with
;      push word sprite_art / push word SPRITE_ART_BYTES / call DecodeHex
;  Each bitmap is 16 characters per row, 16 rows (the Super hero has 32 rows).
;  The last row is where the feet are, so hero_feet_y matches the bitmap.
; ============================================================================
sprite_art:
spr_hero_stand:
        db "....FFFFFF......"
        db "...F888888FF...."
        db "..F8888888888F.."
        db "..FEEE99E9FFF..."
        db ".FE9E999E999F..."
        db ".FEE9999E9999F.."
        db "..FFF9999999FF.."
        db "...F88DDDD88F..."
        db "..F888DDDD888F.."
        db "..F89DD77DD98F.."
        db "..F99DDDDDD99F.."
        db "...FDDDDDDDDF..."
        db "...FDDD..DDDF..."
        db "..FEEE....EEEF.."
        db "..FEEEF..FEEEF.."
        db ".FFFFFF..FFFFFF."
spr_hero_walk:
        db "....FFFFFF......"
        db "...F888888FF...."
        db "..F8888888888F.."
        db "..FEEE99E9FFF..."
        db ".FE9E999E999F..."
        db ".FEE9999E9999F.."
        db "..FFF9999999FF.."
        db "...F88DDDD88F..."
        db "..F888DDDD888F.."
        db "..F89DD77DD98F.."
        db "..F99DDDDDD99F.."
        db "...FDDDDDDDDF..."
        db "..FDDDDF.FDDDF.."
        db "..FEEEEF.FEEF..."
        db ".FEEEEF..FEEF..."
        db ".FFFFFF..FFFF..."
spr_hero_jump:
        db "....FFFFFF......"
        db "...F888888FF...."
        db "..F8888888888F.."
        db "..FEEE99E9FFF..."
        db ".FE9E999E999F..."
        db ".FEE9999E9999F.."
        db "..FFF9999999FF.."
        db "..F8FDDDDDDF8F.."
        db ".F88FDDDDDDF88F."
        db ".F99FDD77DDF99F."
        db "..FFFDDDDDDFFF.."
        db ".FDDDDF..FDDDDF."
        db ".FDDDF....FDDDF."
        db "FEEEF......FEEEF"
        db "FEEEF......FEEEF"
        db "FFFFF......FFFFF"
spr_goomba_a:
        db "................"
        db ".....FFFFFF....."
        db "...FFAAAAAAFF..."
        db "..FAAAAAAAAAAF.."
        db ".FAAAAAAAAAAAAF."
        db ".FAABBAAAABBAAF."
        db "FAAABFAAAAFBAAAF"
        db "FAAABBAAAABBAAAF"
        db "FAAAAAAAAAAAAAAF"
        db ".FAAAAAAAAAAAAF."
        db "..FFCCCCCCCCFF.."
        db "...FCCCCCCCCF..."
        db "...FCCCCCCCCF..."
        db "..FFFFCCCCFFFF.."
        db ".FEEEEF..FEEEEF."
        db ".FFFFFF..FFFFFF."
spr_goomba_b:
        db "................"
        db ".....FFFFFF....."
        db "...FFAAAAAAFF..."
        db "..FAAAAAAAAAAF.."
        db ".FAAAAAAAAAAAAF."
        db ".FAABBAAAABBAAF."
        db "FAAABFAAAAFBAAAF"
        db "FAAABBAAAABBAAAF"
        db "FAAAAAAAAAAAAAAF"
        db ".FAAAAAAAAAAAAF."
        db "..FFCCCCCCCCFF.."
        db "...FCCCCCCCCF..."
        db "...FCCCCCCCCF..."
        db "..FFFFCCCCFFFF.."
        db "...FEEF..FEEEEF."
        db "...FFFF..FFFFFF."
spr_goomba_flat:
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "..FFFFFFFFFFFF.."
        db ".FAAAAAAAAAAAAF."
        db "FAABBAAAAAABBAAF"
        db "FAAAAAAAAAAAAAAF"
        db ".FCCCCCCCCCCCCF."
        db "..FFFFFFFFFFFF.."
spr_koopa_a:
        db "......FFFF......"
        db ".....FCCCCF....."
        db "....FCCCCCCF...."
        db "....FCFCCCCCF..."
        db "....FCCCCCCFF..."
        db ".....FFCCFF....."
        db "...FFF44444FFF.."
        db "..F4422222244F.."
        db "..F4222222224F.."
        db "..F4222552224F.."
        db "..F4222222224F.."
        db "...F44222244F..."
        db "....FFFFFFFF...."
        db "...FCCF..FCCF..."
        db "..FCCCF..FCCCF.."
        db ".FFFFFF..FFFFFF."
spr_koopa_b:
        db "......FFFF......"
        db ".....FCCCCF....."
        db "....FCCCCCCF...."
        db "....FCFCCCCCF..."
        db "....FCCCCCCFF..."
        db ".....FFCCFF....."
        db "...FFF44444FFF.."
        db "..F4422222244F.."
        db "..F4222222224F.."
        db "..F4222552224F.."
        db "..F4222222224F.."
        db "...F44222244F..."
        db "....FFFFFFFF...."
        db "....FCCF.FCCF..."
        db "...FCCCF.FCCCF.."
        db "..FFFFFF.FFFFFF."
spr_shell:
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "................"
        db "....FFFFFFFF...."
        db "..FF44444444FF.."
        db ".F442222222244F."
        db "F44222222222244F"
        db "F42225522552224F"
        db "F44222222222244F"
        db ".F442222222244F."
        db "..FFCCCCCCCCFF.."
        db "....FFCCCCFF...."
        db "......FFFF......"
spr_mushroom:
        db ".....FFFFFF....."
        db "...FF888888FF..."
        db "..F8BBB88BBB88F."
        db ".F88BBB88BBB88F."
        db ".F888B8888B888F."
        db "F88888888888888F"
        db "FFFFFFFFFFFFFFFF"
        db "..FCCCCCCCCCCF.."
        db "..FCCFCCCCFCCF.."
        db "..FCCFCCCCFCCF.."
        db "..FCCCCCCCCCCF.."
        db "..FCCCCCCCCCCF.."
        db "..FCCCCCCCCCCF.."
        db "...FCCCCCCCCF..."
        db "....FFCCCCFF...."
        db "......FFFF......"
spr_super_stand:                    ; the only 16 x 32 bitmap (SPR_TALL)
        db "....FFFFFF......"
        db "...F888888FF...."
        db "..F8888888888F.."
        db "..F8888888888F.."
        db "..FEEE99E9FFF..."
        db ".FE9E999E999F..."
        db ".FEE9999E9999F.."
        db ".FEEE999999999F."
        db "..FFF9999999FF.."
        db "...F9999999F...."
        db "...F88DDDD88F..."
        db "..F888DDDD888F.."
        db "..F888DDDD888F.."
        db ".F8889DDDD9888F."
        db ".F99FDD77DDF99F."
        db ".F99FDDDDDDF99F."
        db "..FFFDDDDDDFFF.."
        db "...FDDDDDDDDF..."
        db "...FDDDDDDDDF..."
        db "...FDDDDDDDDF..."
        db "...FDDDDDDDDF..."
        db "...FDDDDDDDDF..."
        db "...FDDDD..DDDF.."
        db "...FDDDD..DDDF.."
        db "..FDDDF...FDDDF."
        db "..FDDDF...FDDDF."
        db "..FDDDF...FDDDF."
        db "..FEEEF...FEEEF."
        db "..FEEEEF..FEEEEF"
        db ".FEEEEEF..FEEEEF"
        db ".FEEEEEF..FEEEEF"
        db ".FFFFFFF..FFFFFF"
