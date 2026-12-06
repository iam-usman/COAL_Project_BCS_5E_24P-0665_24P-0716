; ============================================================================
;  video.inc  -  Video mode, palette, frame buffer, pixels and rectangles
;                                                         Modules 2 and 5
;
;  Calling convention used by the WHOLE project (details in SPEC.md):
;    * inputs are pushed on the stack, left to right, one word each
;    * the procedure removes them itself with RET n (n = 2 x number of inputs)
;    * inside, BP points at the saved BP:  [bp+4] = LAST input pushed,
;      [bp+6] = the one before it, and so on
;    * every register is preserved except the ones listed under "Changes"
;
;  All drawing goes into the off-screen frame buffer (segment in fb_seg).
;  Present copies the finished picture to video memory in one block move.
; ============================================================================


; ----------------------------------------------------------------------------
; AllocFrameBuffer
; Purpose : A .COM program owns all free memory, so first give back everything
;           except 64 KB (code, data, stack), then ask DOS for a separate
;           64,000-byte block and remember its segment in fb_seg.
; Inputs  : ES = PSP segment (true when the program has just been started)
; Outputs : CF = 0 and fb_seg set on success, CF = 1 if DOS refused
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
AllocFrameBuffer:
        push ax
        push bx
        mov  ah, 4Ah                ; DOS: resize memory block
        mov  bx, 1000h              ; keep 4096 paragraphs = 64 KB
        int  21h
        jc   .done                  ; CF = 1 stays set for the caller
        mov  ah, 48h                ; DOS: allocate memory
        mov  bx, FB_PARAS           ; 4000 paragraphs = 64,000 bytes
        int  21h
        jc   .done
        mov  [fb_seg], ax           ; AX = segment of the new block
        clc
.done:
        pop  bx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; FreeFrameBuffer
; Purpose : Gives the frame buffer back to DOS (called on every exit path).
; Inputs  : none        Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
FreeFrameBuffer:
        push ax
        push es
        mov  ax, [fb_seg]
        test ax, ax
        jz   .done                  ; nothing was allocated
        mov  es, ax
        mov  ah, 49h                ; DOS: free memory block (ES = its segment)
        int  21h
        mov  word [fb_seg], 0
.done:
        pop  es
        pop  ax
        ret


; ----------------------------------------------------------------------------
; SetVideoMode13
; Purpose : Switches to VGA Mode 13h (320 x 200, 256 colours).
; Inputs  : none        Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
SetVideoMode13:
        pusha
        mov  ax, 0013h
        int  10h
        popa
        ret


; ----------------------------------------------------------------------------
; SetTextMode
; Purpose : Returns to 80 x 25 text mode (used when leaving the game).
; Inputs  : none        Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
SetTextMode:
        pusha
        mov  ax, 0003h
        int  10h
        popa
        ret


; ----------------------------------------------------------------------------
; SetPalette
; Purpose : Loads our 16 game colours into VGA colour registers 0..15
;           (BIOS function 10h/12h: set a block of DAC registers).
; Inputs  : the table "palette" in the data segment (6-bit R, G, B each)
; Outputs : none        Changes : no registers
; ----------------------------------------------------------------------------
SetPalette:
        pusha
        push es
        push ds
        pop  es                     ; ES = DS: the table is in our own segment
        mov  ax, 1012h
        xor  bx, bx                 ; first colour register = 0
        mov  cx, 16                 ; number of registers
        mov  dx, palette            ; ES:DX -> table
        int  10h
        pop  es
        popa
        ret


; ----------------------------------------------------------------------------
; ClearBuffer(colour)
; Purpose : Fills the whole frame buffer with one colour using REP STOSW
;           (one block fill, not a pixel loop).
; Inputs  : [bp+4] = colour (low byte)
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
ClearBuffer:
        push bp
        mov  bp, sp
        push ax
        push cx
        push di
        push es
        mov  es, [fb_seg]
        xor  di, di
        mov  al, [bp+4]
        mov  ah, al                 ; AX = two pixels of the same colour
        mov  cx, FB_WORDS
        cld
        rep  stosw
        pop  es
        pop  di
        pop  cx
        pop  ax
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; Present
; Purpose : Copies the finished frame buffer to video memory with one
;           REP MOVSW. Call once per frame, after everything is drawn.
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
Present:
        push ax
        push cx
        push si
        push di
        push ds
        push es
        mov  ax, [fb_seg]           ; read the variable BEFORE changing DS
        mov  ds, ax                 ; DS:SI = frame buffer
        mov  ax, VIDEO_SEG
        mov  es, ax                 ; ES:DI = video memory
        xor  si, si
        xor  di, di
        mov  cx, FB_WORDS
        cld
        rep  movsw
        pop  es
        pop  ds
        pop  di
        pop  si
        pop  cx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; PutPixel(x, y, colour)
; Purpose : Plots one pixel into the frame buffer. A pixel outside the
;           320 x 200 screen is ignored, so memory is never corrupted.
;           Offset = y*320 + x = (y*256) + (y*64) + x, done with shifts.
; Inputs  : [bp+8] = x (signed)   [bp+6] = y (signed)   [bp+4] = colour (low byte)
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
PutPixel:
        push bp
        mov  bp, sp
        push ax
        push bx
        push di
        push es
        mov  ax, [bp+8]             ; ax = x
        mov  bx, [bp+6]             ; bx = y
        cmp  ax, SCREEN_W
        jae  .done                  ; unsigned compare also rejects negative x
        cmp  bx, SCREEN_H
        jae  .done                  ; ... and negative y
        mov  di, bx
        shl  di, 8                  ; y * 256
        shl  bx, 6                  ; y * 64
        add  di, bx                 ; y * 320
        add  di, ax                 ; + x
        mov  es, [fb_seg]
        mov  al, [bp+4]
        mov  [es:di], al
.done:
        pop  es
        pop  di
        pop  bx
        pop  ax
        pop  bp
        ret  6


; ----------------------------------------------------------------------------
; FillRect(x, y, w, h, colour)
; Purpose : Fills a rectangle in the frame buffer, clipped to the screen
;           (any part outside is simply not drawn). Each row is one REP STOSB.
; Inputs  : [bp+12] = x   [bp+10] = y   [bp+8] = width   [bp+6] = height
;           [bp+4]  = colour (low byte)        (x and y may be negative)
; Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
FillRect:
        push bp
        mov  bp, sp
        pusha
        push es
        mov  ax, [bp+12]            ; ax = left edge  (x0)
        mov  bx, [bp+10]            ; bx = top edge   (y0)
        mov  cx, ax
        add  cx, [bp+8]             ; cx = right edge (x1, exclusive)
        mov  dx, bx
        add  dx, [bp+6]             ; dx = bottom edge (y1, exclusive)
        ; ---- clip to the screen ----
        test ax, ax
        jns  .left_ok
        xor  ax, ax                 ; x0 < 0  ->  0
.left_ok:
        test bx, bx
        jns  .top_ok
        xor  bx, bx                 ; y0 < 0  ->  0
.top_ok:
        cmp  cx, SCREEN_W
        jle  .right_ok
        mov  cx, SCREEN_W           ; x1 > 320 -> 320
.right_ok:
        cmp  dx, SCREEN_H
        jle  .bottom_ok
        mov  dx, SCREEN_H           ; y1 > 200 -> 200
.bottom_ok:
        sub  cx, ax                 ; cx = visible width
        jle  .done                  ; nothing left to draw
        sub  dx, bx                 ; dx = visible height
        jle  .done
        ; ---- di = y0*320 + x0 ----
        mov  di, bx
        shl  di, 8
        shl  bx, 6
        add  di, bx
        add  di, ax
        mov  si, SCREEN_W
        sub  si, cx                 ; si = bytes to skip to reach the next row
        mov  es, [fb_seg]
        mov  al, [bp+4]
        cld
.row:
        push cx
        rep  stosb                  ; one row of the rectangle
        pop  cx
        add  di, si
        dec  dx
        jnz  .row
.done:
        pop  es
        popa
        pop  bp
        ret  10
