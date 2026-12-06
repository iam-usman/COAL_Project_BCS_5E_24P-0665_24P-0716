; ============================================================================
;  input.inc  -  Keyboard interrupt and key table                  (Module 7)
;
;  The keyboard controller sends one byte per event to port 60h and raises
;  INT 09h. We replace the BIOS handler by our own, which only keeps a table:
;      key_state[scan code] = 1 while the key is held, 0 when released.
;  A key press sends its scan code; a release sends the same code with bit 7
;  set (code OR 80h). The grey arrow keys first send a prefix byte 0E0h.
;  The game loop never waits for keys: it just asks IsKeyDown(scan).
;  NOTE: while our handler is installed the BIOS keyboard (INT 16h) gets no
;  keys, so every "press a key" wait must happen before InstallKeyboard.
; ============================================================================

; JKEY scancode, label   -> jumps to label if that key is held (changes AL, flags)
%macro JKEY 2
        push word %1
        call IsKeyDown
        test al, al
        jnz  %2
%endmacro

; KEYMOVE scancode, variable, delta   -> adds delta to the word variable while
; the key is held (TEMPORARY test helper; changes AX, flags)
%macro KEYMOVE 3
        push word %1
        call IsKeyDown
        xor  ah, ah                 ; ax = 1 if held, else 0
        imul ax, ax, %3             ; ax = delta if held, else 0
        add  [%2], ax
%endmacro

; ----------------------------------------------------------------------------
; InstallKeyboard
; Purpose : Clears the key table, remembers the old INT 09h vector and puts
;           our handler (KeyboardISR) in its place. Does nothing if already
;           installed (so the old vector can never be overwritten by ours).
;           Uses DOS function 35h (get vector) and 25h (set vector); these
;           are fine here because they run in the normal program, not in
;           the interrupt handler.
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; Stack   : 6 pushes at the start, 6 pops at .done - every path ends there.
; ----------------------------------------------------------------------------
InstallKeyboard:
        push ax
        push bx
        push cx
        push dx
        push di
        push es
        cmp  byte [kbd_installed], 0
        jne  .done                  ; already installed: leave everything alone
        push ds
        pop  es                     ; ES = DS so STOSW writes into our table
        mov  di, key_state
        mov  cx, 64                 ; 128 bytes = 64 words
        xor  ax, ax
        cld
        rep  stosw                  ; all keys "not held"
        mov  byte [key_extended], 0
        mov  ax, 3509h              ; DOS: get interrupt vector 09h -> ES:BX
        int  21h
        mov  [old_int9_off], bx
        mov  [old_int9_seg], es
        mov  dx, KeyboardISR        ; DS:DX = address of our handler
        mov  ax, 2509h              ; DOS: set interrupt vector 09h
        int  21h
        mov  byte [kbd_installed], 1
.done:
        pop  es
        pop  di
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; RemoveKeyboard
; Purpose : Gives INT 09h back to the BIOS (the vector saved by
;           InstallKeyboard). Safe to call even if nothing was installed.
;           Must run before the program ends, or DOS would be left pointing
;           at code that no longer exists.
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; Stack   : push ax, push dx, (push ds ... pop ds), pop dx, pop ax.
; ----------------------------------------------------------------------------
RemoveKeyboard:
        push ax
        push dx
        cmp  byte [kbd_installed], 0
        je   .done
        mov  dx, [old_int9_off]
        mov  ax, [old_int9_seg]
        push ds
        mov  ds, ax                 ; DS:DX = the old BIOS handler
        mov  ax, 2509h              ; DOS: set interrupt vector 09h
        int  21h
        pop  ds                     ; our own DS again
        mov  byte [kbd_installed], 0
.done:
        pop  dx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; IsKeyDown(scan)
; Purpose : Tells whether a key is held right now.
; Inputs  : [bp+4] = scan code (bit 7 is ignored)
; Outputs : AL = 1 if held, 0 if not
; Changes : AL and flags only
; ----------------------------------------------------------------------------
IsKeyDown:
        push bp
        mov  bp, sp
        push bx
        mov  bx, [bp+4]
        and  bx, 7Fh                ; keep the index inside the 128-byte table
        mov  al, [key_state+bx]
        pop  bx
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; KeyboardISR  (hardware interrupt 09h - NOT called by our own code)
; Purpose : Reads one byte from the keyboard controller and updates key_state.
;           Plan:   0E0h / 0E1h  -> only remember "a prefix came" and stop
;                   byte after a prefix equal to 2Ah -> ignore (the keyboard
;                       sends a fake Shift around some arrow-key events, which
;                       would otherwise look like the run key)
;                   bit 7 clear  -> key_state[code] = 1  (pressed)
;                   bit 7 set    -> key_state[code] = 0  (released)
;           Then it tells the interrupt controller we are finished (EOI).
;           The interrupted program may be inside DOS or the BIOS, where DS
;           is something else, so DS is set to our segment first (in a .COM
;           file CS = DS). No string instructions are used, so the direction
;           flag is never touched.
; Registers: AX, BX and DS are saved and restored. Flags come back via IRET.
; Stack   : 3 pushes at the top, 3 pops at .done, then IRET.
; ----------------------------------------------------------------------------
KeyboardISR:
        push ax
        push bx
        push ds
        push cs
        pop  ds                     ; DS = our data segment
        in   al, 60h                ; the byte from the keyboard controller
        cmp  al, 0E0h
        je   .prefix
        cmp  al, 0E1h
        je   .prefix
        mov  ah, al                 ; AH = raw byte (bit 7 = release)
        and  al, 7Fh                ; AL = scan code
        cmp  byte [key_extended], 0
        je   .store                 ; no prefix before this byte
        mov  byte [key_extended], 0 ; the prefix is used up now
        cmp  al, 2Ah
        je   .done                  ; fake Shift: ignore
.store:
        mov  bl, al
        xor  bh, bh                 ; BX = scan code = table index
        test ah, 80h
        jnz  .release
        mov  byte [key_state+bx], 1
        jmp  .done
.release:
        mov  byte [key_state+bx], 0
        jmp  .done
.prefix:
        mov  byte [key_extended], 1 ; the next byte belongs to this prefix
.done:
        mov  al, 20h
        out  20h, al                ; end of interrupt for the PIC
        pop  ds
        pop  bx
        pop  ax
        iret


; ---- data used only by this module (key_state itself is in data.inc) ------
key_extended    db 0                ; 1 = the previous byte was a 0E0h/0E1h prefix
kbd_installed   db 0                ; 1 = our handler is in INT 09h
old_int9_off    dw 0                ; saved BIOS vector: offset
old_int9_seg    dw 0                ; saved BIOS vector: segment
