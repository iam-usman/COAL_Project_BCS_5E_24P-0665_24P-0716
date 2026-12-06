; ============================================================================
;  timer.inc  -  Game timer (INT 08h), frame wait, level clock     (Module 8)
;
;  The PC has a timer chip (the PIT). Its channel 0 counts down from a number
;  called the "divisor" and raises INT 08h every time it reaches zero. The chip
;  is fed 1,193,182 pulses per second, so   ticks per second = 1193182 / divisor.
;    * DOS/BIOS normally uses divisor 0 (= 65536)  ->  about 18.2 ticks/second.
;    * We use divisor 39772                        ->  about 30.0 ticks/second.
;  One tick = one game frame. INVULN_TICKS = 60 is therefore about 2 seconds.
;
;  OUR CHOICE FOR DOS'S OWN CLOCK (the BIOS time-of-day counter):
;    We CHAIN to the old BIOS handler, but only at its old rate of 18.2 Hz.
;    A 16-bit accumulator (chain_acc) adds 39772 on every game tick. Each time
;    the sum overflows past 65535 (that happens 18.2 times per second, because
;    39772 / 65536 of an old tick passes with every new tick) we jump to the
;    old handler, which updates the DOS clock and sends the EOI itself. So the
;    DOS clock keeps correct time while the game runs.
;    On exit RemoveTimer puts the divisor back to 0 and restores the vector.
;
;  What the interrupt handler (TimerISR) does on every tick:
;    tick_count := tick_count + 1
;    second_ticks := second_ticks + 1; after 30 of them: second_ticks := 0 and
;    time_left := time_left - 1 (never below 0).
;  The game loop calls WaitTick once per frame to wait for the next tick.
; ============================================================================

PIT_DIVISOR     equ 39772           ; 1193182 / 39772 = 30.0006 ticks per second
TICKS_PER_SEC   equ 30              ; ticks that make one second of level time


; ----------------------------------------------------------------------------
; InstallTimer
; Purpose : Clears the tick counters, remembers the old INT 08h vector, puts
;           TimerISR in its place and reprograms PIT channel 0 to 30 Hz.
;           Does nothing if already installed (the saved old vector can never
;           be overwritten by our own address). DOS functions 35h/25h are fine
;           here: this runs in the normal program, not in the interrupt.
;           time_left is NOT touched (the level start code sets it).
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; Stack   : 4 pushes at the top, 4 pops at .done - every path ends there.
; ----------------------------------------------------------------------------
InstallTimer:
        push ax
        push bx
        push dx
        push es
        cmp  byte [timer_installed], 0
        jne  .done                  ; already installed: leave everything alone
        xor  ax, ax
        mov  [tick_count], ax       ; start counting from zero
        mov  [tick_seen], ax
        mov  [chain_acc], ax
        mov  byte [second_ticks], 0
        mov  ax, 3508h              ; DOS: get interrupt vector 08h -> ES:BX
        int  21h
        mov  [old_int8_off], bx
        mov  [old_int8_seg], es
        mov  dx, TimerISR           ; DS:DX = address of our handler
        mov  ax, 2508h              ; DOS: set interrupt vector 08h
        int  21h
        cli                         ; the three PIT writes must not be interrupted
        mov  al, 36h                ; channel 0, low byte then high byte, mode 3
        out  43h, al                ; PIT command register
        mov  al, PIT_DIVISOR & 0FFh
        out  40h, al                ; divisor, low byte
        mov  al, PIT_DIVISOR >> 8
        out  40h, al                ; divisor, high byte
        sti
        mov  byte [timer_installed], 1
.done:
        pop  es
        pop  dx
        pop  bx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; RemoveTimer
; Purpose : Puts the PIT back to its normal 18.2 Hz (divisor 0 means 65536)
;           and gives INT 08h back to the BIOS. Safe to call even if the timer
;           was never installed. Must run before the program ends, otherwise
;           DOS would be left calling code that no longer exists.
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; Stack   : push ax, push dx, (push ds ... pop ds), pop dx, pop ax.
; ----------------------------------------------------------------------------
RemoveTimer:
        push ax
        push dx
        cmp  byte [timer_installed], 0
        je   .done
        cli
        mov  al, 36h                ; channel 0, low/high byte, mode 3
        out  43h, al
        xor  al, al                 ; divisor 0 = 65536 = the old 18.2 Hz
        out  40h, al
        out  40h, al
        sti
        mov  dx, [old_int8_off]
        mov  ax, [old_int8_seg]
        push ds
        mov  ds, ax                 ; DS:DX = the old BIOS handler
        mov  ax, 2508h              ; DOS: set interrupt vector 08h
        int  21h
        pop  ds                     ; our own DS again
        mov  byte [timer_installed], 0
.done:
        pop  dx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; WaitTick
; Purpose : Waits until the timer interrupt has counted at least one new tick
;           since the last call, then marks that tick as handled.
;           Each game frame calls it once, so the game runs at 30 frames/s.
;           While waiting the CPU sleeps with HLT (it wakes at the next
;           interrupt). CLI before the test and STI right before HLT make sure
;           a tick can not slip in between the test and the HLT (STI takes
;           effect only after the next instruction, so STI + HLT is safe).
;           If a frame took LONGER than one tick: tick_count is already ahead,
;           so WaitTick returns at once and tick_seen jumps up to tick_count.
;           The missed ticks are forgotten, never "caught up": the game just
;           runs slower on a slow computer, it never speeds up or hangs.
;           (The level clock still keeps real time: it lives in the ISR.)
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; Note    : needs interrupts enabled and the timer installed, else it waits
;           for ever. Returns with interrupts enabled.
; Stack   : push ax at the top, pop ax at the bottom.
; ----------------------------------------------------------------------------
WaitTick:
        push ax
.check:
        cli                         ; no tick may arrive between test and HLT
        mov  ax, [tick_count]
        cmp  ax, [tick_seen]
        jne  .new_tick
        sti                         ; interrupts on again only after the next line
        hlt                         ; sleep until the next interrupt
        jmp  .check
.new_tick:
        sti
        mov  [tick_seen], ax        ; this tick is now handled
        pop  ax
        ret


; ----------------------------------------------------------------------------
; TimerISR  (hardware interrupt 08h - NOT called by our own code)
; Purpose : Runs 30 times per second. Counts ticks and seconds (see the top of
;           this file), then either sends the EOI itself or hands over to the
;           old BIOS handler (18.2 times per second, see "chain_acc").
;           The interrupted program may be inside DOS or the BIOS where DS is
;           something else, so DS is set to our segment first (.COM: CS = DS).
;           No DOS/BIOS calls and no string instructions (the direction flag
;           is never touched). Flags come back through IRET.
; Registers: AX and DS are saved and restored.
; Stack   : push ax, push ds at the top. Path 1 (.eoi): pop ds, pop ax, IRET.
;           Path 2 (.chain): pop ds, pop ax, then JMP FAR to the old handler,
;           which finds the original interrupt frame and ends with its IRET.
; ----------------------------------------------------------------------------
TimerISR:
        push ax
        push ds
        push cs
        pop  ds                     ; DS = our data segment
        inc  word [tick_count]      ; one more game tick
        cmp  byte [clock_running], 0
        je   .no_second             ; clock frozen (pause, death, screens): no second counting
        inc  byte [second_ticks]
        cmp  byte [second_ticks], TICKS_PER_SEC
        jb   .no_second
        mov  byte [second_ticks], 0 ; 30 ticks = one second has passed
        cmp  word [time_left], 0
        je   .no_second             ; the level clock stops at 0
        dec  word [time_left]
.no_second:
        add  word [chain_acc], PIT_DIVISOR
        jc   .chain                 ; sum passed 65535: BIOS tick is due
        mov  al, 20h
        out  20h, al                ; EOI: tell the interrupt controller we are done
        pop  ds
        pop  ax
        iret
.chain:
        pop  ds
        pop  ax
        jmp  far [cs:old_int8_off]  ; BIOS handler (it sends the EOI by itself)


; ---- data used only by this module (the counters are in data.inc) ----------
chain_acc       dw 0                ; adds PIT_DIVISOR per tick; carry = BIOS tick due
timer_installed db 0                ; 1 = our handler is in INT 08h
old_int8_off    dw 0                ; saved BIOS vector: offset  (these two words
old_int8_seg    dw 0                ; saved BIOS vector: segment  must stay together)
