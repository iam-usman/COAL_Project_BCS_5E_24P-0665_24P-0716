; ============================================================================
;  combat.inc  -  Mario against enemies and shells: stomp, hurt, kick   (Module 11)
;
;  ResolveEnemies is frame order step 5 (enemy part). It follows the manual's
;  order, one pass per rule, so the order does not depend on the table order:
;    pass 1  STOMPS    for every enemy: boxes overlap AND Mario was moving down
;                      AND his feet in the previous frame were above the middle
;                      of the enemy  -> enemy defeated, chain points, bounce.
;    pass 2  SIDE      boxes overlap (stomp did not happen): walker or sliding
;                      shell -> HurtHero (does nothing while blinking);
;                      still shell -> KICK (+400, it slides away, no damage).
;    pass 3  SHELLS    a sliding shell removes every walking Goomba / Koopa it
;                      touches (+500 each).
;  "Moving down" is read ONCE at the start (stomp_ok), so two enemies stomped
;  in the same frame both count, even though the first stomp already bounced Mario.
;
;  STOMP TEST (the formula)
;       hero_vy > 0   and   previous feet row <= enemy_y + ENEMY_HB_Y + ENEMY_HB_H/2
;  hero_prev_feet_y is written at the start of UpdateHero (hero.inc).
;
;  CHAIN: hero_stomp_chain counts stomps since the last landing (HeroGroundProbe
;  in hero.inc sets it to 0 on solid ground - checked). Stomp number n gives
;  stomp_points[n-1]; from the 11th stomp on: +1 life, no points.
; ============================================================================

STOMP_CHAIN_MAX equ 11              ; chain counter stops here (11 = life for ever after)


; ----------------------------------------------------------------------------
; HeroTouchesEnemy(ptr)
; Purpose : Do Mario's hitbox (HeroBox: 12 wide, 16 or 32 high) and the shrunk
;           enemy box (x+2, y+2, 12 x 14) overlap?  (Enemy boxes are 2 pixels
;           smaller than the picture on each side, so touching corners are fair.)
; Inputs  : [bp+4] = record address
; Outputs : CF = 1 overlap        Changes : flags only
; ----------------------------------------------------------------------------
HeroTouchesEnemy:
        push bp
        mov  bp, sp
        push ax
        push bx
        push cx
        push dx
        push si
        mov  si, [bp+4]
        call HeroBox                ; AX = x, BX = y, CX = w, DX = h
        push ax
        push bx
        push cx
        push dx
        mov  ax, [si+EN_X]
        add  ax, ENEMY_HB_X
        push ax
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        add  bx, ENEMY_HB_Y
        push bx
        push word ENEMY_HB_W
        push word ENEMY_HB_H
        call RectOverlap
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; StompTest(ptr)
; Purpose : Is the contact with this enemy a stomp? Needs stomp_ok = 1 (Mario
;           was moving down when ResolveEnemies started) and the previous feet
;           row at or above the middle of the enemy box (enemy_y + 2 + 7).
; Inputs  : [bp+4] = record address
; Outputs : CF = 1 stomp        Changes : flags only
; ----------------------------------------------------------------------------
StompTest:
        push bp
        mov  bp, sp
        push ax
        push bx
        push si
        cmp  byte [stomp_ok], 0
        je   .no
        mov  si, [bp+4]
        mov  bl, [si+EN_Y+1]
        xor  bh, bh
        add  bx, ENEMY_HB_Y+ENEMY_HB_H/2    ; BX = middle of the enemy box
        mov  al, [hero_prev_feet_y+1]       ; feet row at the start of the tick
        xor  ah, ah
        cmp  ax, bx
        ja   .no                    ; feet were already below the middle: side hit
        stc
        jmp  .done
.no:
        clc
.done:
        pop  si
        pop  bx
        pop  ax
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; StompScore
; Purpose : Pays for one stomp. n = chain counter before the stomp (0..11):
;           n < 10 -> AddScore(stomp_points[n]); n >= 10 (11th stomp or more)
;           -> AddLife. The counter then goes up by one (stops at 11).
; Inputs  : hero_stomp_chain        Outputs : hero_stomp_chain, score / lives
; Changes : no registers
; ----------------------------------------------------------------------------
StompScore:
        pusha
        xor  ax, ax
        mov  al, [hero_stomp_chain]
        cmp  al, STOMP_CHAIN_MAX
        jae  .counted
        inc  byte [hero_stomp_chain]
.counted:
        cmp  al, 10
        jae  .life
        mov  bx, ax
        shl  bx, 1                  ; word table: index * 2
        push word [stomp_points+bx]
        push word 0
        call AddScore
        jmp  .done
.life:
        call AddLife
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; StompBounce
; Purpose : Mario bounces up: hero_vy := STOMP_BOUNCE (-3.0), or the higher
;           STOMP_BOUNCE_HIGH (-4.0) while SPACE is held.
; Inputs  : key table        Outputs : hero_vy        Changes : flags only
; ----------------------------------------------------------------------------
StompBounce:
        push ax
        push word SC_SPACE
        call IsKeyDown
        test al, al
        mov  ax, STOMP_BOUNCE       ; (MOV keeps the flags of TEST)
        jz   .store
        mov  ax, STOMP_BOUNCE_HIGH
.store:
        mov  [hero_vy], ax
        mov  byte [hero_on_ground], 0
        pop  ax
        ret


; ----------------------------------------------------------------------------
; KickShell(ptr)
; Purpose : A still shell is kicked: +400 points, state = sliding at SHELL_SPD
;           AWAY from Mario (Mario left of the shell -> it goes right), and a
;           grace time of SHELL_GRACE frames in which it ignores Mario.
; Inputs  : [bp+4] = record address
; Outputs : the record, score        Changes : no registers
; ----------------------------------------------------------------------------
KickShell:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+4]
        mov  byte [si+EN_STATE], ES_SHELL_SLIDE
        mov  byte [si+EN_TIMER], SHELL_GRACE
        mov  word [si+EN_VX], SHELL_SPD     ; to the right ...
        mov  ax, [hero_x]
        cmp  ax, [si+EN_X]
        jl   .scored                ; Mario is on its left: right is correct
        mov  word [si+EN_VX], -SHELL_SPD    ; ... else to the left
.scored:
        push word SCORE_KICK
        push word 0
        call AddScore
        popa
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; ResolveEnemies      (frame order step 5, enemies)
; Purpose : The three passes described at the top of the file. Passes 1 and 2
;           are skipped when Mario is already dead.
;           Registers inside: SI = record, CX = records left, DI = second record.
; Inputs  : enemy_table, hero variables        Changes : no registers
; ----------------------------------------------------------------------------
ResolveEnemies:
        pusha
        cmp  byte [hero_dead], 0
        jne  .shells
        mov  byte [stomp_ok], 0
        cmp  word [hero_vy], 0
        jle  .not_falling           ; signed: only a positive speed = moving down
        mov  byte [stomp_ok], 1
.not_falling:
        ; ================= pass 1: stomps =================
        mov  si, enemy_table
        mov  cx, MAX_ENEMIES
.p1:
        cmp  byte [si+EN_TYPE], ET_NONE
        je   .p1_next
        mov  al, [si+EN_STATE]
        cmp  al, ES_WALK
        je   .p1_try
        cmp  al, ES_SHELL_STILL
        je   .p1_shell
        cmp  al, ES_SHELL_SLIDE
        jne  .p1_next
.p1_shell:
        cmp  byte [si+EN_TIMER], 0
        jne  .p1_next               ; grace time: ignores Mario
.p1_try:
        push si
        call HeroTouchesEnemy
        jnc  .p1_next
        push si
        call StompTest
        jnc  .p1_next
        ; ---- a stomp ----
        cmp  byte [si+EN_STATE], ES_SHELL_STILL
        je   .p1_kick               ; stomping a still shell = kick (+400)
        call StompScore             ; Goomba, Koopa, moving shell: chain points
        cmp  byte [si+EN_TYPE], ET_GOOMBA
        jne  .p1_to_shell
        mov  byte [si+EN_STATE], ES_FLAT        ; Goomba: flat for ~1 s
        mov  byte [si+EN_TIMER], ENEMY_FLAT_TICKS
        mov  word [si+EN_VX], 0
        jmp  .p1_bounce
.p1_to_shell:
        mov  byte [si+EN_TYPE], ET_SHELL        ; Koopa or sliding shell
        mov  byte [si+EN_STATE], ES_SHELL_STILL
        mov  byte [si+EN_TIMER], SHELL_GRACE
        mov  word [si+EN_VX], 0
        jmp  .p1_bounce
.p1_kick:
        push si
        call KickShell
.p1_bounce:
        call StompBounce
.p1_next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .p1
        ; ================= pass 2: side contact =================
        mov  si, enemy_table
        mov  cx, MAX_ENEMIES
.p2:
        cmp  byte [si+EN_TYPE], ET_NONE
        je   .p2_next
        mov  al, [si+EN_STATE]
        cmp  al, ES_WALK
        je   .p2_try
        cmp  al, ES_SHELL_STILL
        je   .p2_shell
        cmp  al, ES_SHELL_SLIDE
        jne  .p2_next
.p2_shell:
        cmp  byte [si+EN_TIMER], 0
        jne  .p2_next               ; grace time (also covers just-stomped enemies)
.p2_try:
        push si
        call HeroTouchesEnemy
        jnc  .p2_next
        cmp  byte [si+EN_STATE], ES_SHELL_STILL
        je   .p2_kick
        call HurtHero               ; walker or sliding shell
        jmp  .p2_next
.p2_kick:
        push si
        call KickShell              ; side touch on a still shell: kick, no damage
.p2_next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .p2
        ; ================= pass 3: sliding shells kill =================
.shells:
        mov  si, enemy_table
        mov  cx, MAX_ENEMIES
.p3:
        cmp  byte [si+EN_TYPE], ET_NONE
        je   .p3_next
        cmp  byte [si+EN_STATE], ES_SHELL_SLIDE
        jne  .p3_next
        mov  di, enemy_table        ; inner loop over the victims
        mov  dx, MAX_ENEMIES
.p3_in:
        cmp  di, si
        je   .p3_in_next
        mov  al, [di+EN_TYPE]
        cmp  al, ET_GOOMBA
        je   .p3_victim
        cmp  al, ET_KOOPA
        jne  .p3_in_next
.p3_victim:
        cmp  byte [di+EN_STATE], ES_WALK
        jne  .p3_in_next
        push si
        push di
        call EnemiesOverlap
        jnc  .p3_in_next
        mov  byte [di+EN_TYPE], ET_NONE         ; removed
        push word SCORE_SHELLKILL
        push word 0
        call AddScore
.p3_in_next:
        add  di, ENEMY_SIZE
        dec  dx
        jnz  .p3_in
.p3_next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .p3
        popa
        ret


; ---- data used only by this module ----------------------------------------
; Points for stomp number 1..10 of one jump (manual 5.4); the 11th gives a life.
stomp_points    dw 100, 200, 400, 500, 800, 1000, 2000, 4000, 5000, 8000
