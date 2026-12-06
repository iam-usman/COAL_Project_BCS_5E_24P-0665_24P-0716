; ============================================================================
;  rules.inc  -  Mario's health rules and the per-frame bookkeeping  (Modules 11-13)
;
;  Small procedures that several modules share:
;    HurtHero    enemy touched Mario (Super -> Small + blinking, Small -> dead flag)
;    GrowHero    mushroom collected (Small -> Super, feet stay where they are)
;    CountTimers frame step 6: the invulnerability (blink) counter
;    CheckHeroFlags frame step 7: time_up and the flag pole. Flags only.
;  The level CLOCK itself is counted by the timer interrupt (timer.inc), once
;  per real second, so time_left is always correct even if a frame is late.
; ============================================================================


; ----------------------------------------------------------------------------
; HurtHero
; Purpose : Mario was touched by an enemy (and did not stomp it).
;             hero_invuln > 0 : nothing happens (he is blinking)
;             Super (hp 2)    : becomes Small (hp 1), hero_invuln = INVULN_TICKS
;             Small (hp 1)    : hero_dead := 1 (the death sequence is Module 15)
;           The feet do not move, so the smaller body shrinks towards them.
; Inputs  : hero_hp, hero_invuln        Outputs : hero_hp, hero_invuln, hero_dead
; Changes : flags only
; ----------------------------------------------------------------------------
HurtHero:
        cmp  word [hero_invuln], 0
        jne  .done
        cmp  byte [hero_hp], 2
        jb   .die
        mov  byte [hero_hp], 1
        mov  word [hero_invuln], INVULN_TICKS
        ret
.die:
        mov  byte [hero_dead], 1
.done:
        ret


; ----------------------------------------------------------------------------
; GrowHero
; Purpose : Small -> Super with the FEET FIXED: hero_feet_y is not touched, so
;           the top of the body moves up from feet-16 to feet-32 (DrawHero
;           and HeroBox already compute y_top = feet - height).
;           HEAD CLEARANCE: the 16 new pixel rows (feet-32 .. feet-17) are
;           tested at the left and right side of the hitbox with TileSolid. If
;           a solid tile is there, Mario can NOT grow now: the carry flag
;           comes back 0 and the caller leaves the mushroom where it is, so
;           he can step out from under the ceiling and take it later.
;           Already Super: nothing to change, carry = 1.
; Inputs  : hero_x, hero_feet_y, hero_hp
; Outputs : CF = 1 Mario is Super now (or was)    CF = 0 no room above his head
;           hero_hp = 2 when it worked
; Changes : flags only        Stack: PUSHA / POPA (POPA keeps the flags)
; ----------------------------------------------------------------------------
GrowHero:
        pusha
        cmp  byte [hero_hp], 2
        jae  .ok
        call HeroFeetPx             ; AX = feet
        mov  bx, ax
        sub  bx, HERO_H_SUPER       ; BX = new top row (may be negative: sky)
        mov  dx, bx
        add  dx, TILE_SIZE-1        ; DX = last new row = feet - 17
        mov  si, [hero_x]
        add  si, HB_OFF             ; SI = left column of the hitbox
        mov  di, si
        add  di, HB_W-1             ; DI = right column
        push si
        push bx
        call TileSolid
        jc   .blocked
        push di
        push bx
        call TileSolid
        jc   .blocked
        push si
        push dx
        call TileSolid
        jc   .blocked
        push di
        push dx
        call TileSolid
        jc   .blocked
        mov  byte [hero_hp], 2
.ok:
        stc
        jmp  .done
.blocked:
        clc
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; CountTimers      (frame order step 6)
; Purpose : hero_invuln counts down by 1 per frame while it is above 0.
;           (It used to be done inside UpdateHero; the manual puts it in
;           step 6, so that line was removed from hero.inc.)
; Inputs  : hero_invuln        Outputs : hero_invuln        Changes : flags only
; ----------------------------------------------------------------------------
CountTimers:
        cmp  word [hero_invuln], 0
        je   .done
        dec  word [hero_invuln]
.done:
        ret


; ----------------------------------------------------------------------------
; CheckHeroFlags   (frame order step 7)
; Purpose : Only SETS flags, never starts a sequence:
;             time_left = 0  -> time_up := 1
;             flag pole touched -> level_won, flag_row, points (CheckFlag)
;           hero_dead is set elsewhere (pit in UpdateHero, enemies in combat).
; Inputs  : time_left, hero variables
; Outputs : time_up, level_won, flag_row, score
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
CheckHeroFlags:
        cmp  word [time_left], 0
        jne  .time_ok
        mov  byte [time_up], 1
.time_ok:
        call CheckFlag
        ret
