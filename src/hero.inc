; ============================================================================
;  hero.inc  -  Mario: start values, movement rules, drawing         (Module 9)
;
;  The tile collision, the pixel-by-pixel movement and RectOverlap are in
;  collision.inc (Module 10). This file decides WHAT Mario wants to do each
;  tick (keys -> speeds); collision.inc decides how far he may actually move.
;
;  NUMBERS  (important - read once)
;    hero_x       word, signed, WHOLE world pixels = left edge of the 16-pixel
;                 sprite. hero_xf (byte) is the fraction (1/256 pixel) that
;                 goes with it. So x is "16.8": 16 bits pixels + 8 bits fraction.
;                 (A plain 8.8 word could only count to 255, the level is 960.)
;    hero_feet_y  word, 8.8, unsigned: high byte = y of the row just below the
;                 feet (0..255), low byte = fraction. The level is only 192 high.
;    hero_vx/vy   word, 8.8, SIGNED speeds in pixels per tick (two's complement).
;    Drawing and tile tests only use the whole pixels.
;
;  HITBOX (the rectangle that collides with tiles and enemies)
;    The sprite is 16 pixels wide, but its drawing only uses columns 1..14 and
;    the hitbox is narrower on purpose: 12 pixels wide, starting 2 pixels
;    right of the sprite's left edge, i.e. exactly centred. A smaller box
;    feels fair (you do not get stuck on corners that look free).
;      hitbox left  = hero_x + HB_OFF            (HB_OFF = 2)
;      hitbox right = hero_x + HB_OFF + HB_W - 1 (last pixel column, = hero_x+13)
;      hitbox bottom row = feet - 1,   top row = feet - height
;    The height is 16 for Small and 32 for Super (hero_hp = 2).
; ============================================================================

HB_OFF          equ 2               ; hitbox starts this many pixels right of hero_x
HB_W            equ 12              ; hitbox width in pixels
HB_CENTRE       equ 8               ; hero_x + 8 = middle of sprite and hitbox
HERO_H_SMALL    equ 16              ; body height, Small Mario
HERO_H_SUPER    equ 32              ; body height, Super Mario
HERO_START_X    equ 32              ; world x at the level start (SPEC section 9)
HERO_START_FEET equ 10*TILE_SIZE    ; feet at the top of row 10 = standing on row 9
BRAKE           equ WALK_ACCEL+FRICTION     ; turning around brakes harder
WALK_ANIM_BIT   equ 4               ; walk frame changes every 4 ticks
BLINK_BIT       equ 4               ; invulnerability blink changes every 4 ticks


; ----------------------------------------------------------------------------
; InitHero
; Purpose : Puts Mario at the start of the level: x = 32, feet on row 9,
;           standing still, Small, facing right, alive, not invulnerable.
;           (hero_on_ground starts 0; the first UpdateHero finds the floor.)
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
InitHero:
        mov  word [hero_x], HERO_START_X
        mov  byte [hero_xf], 0
        mov  word [hero_feet_y], HERO_START_FEET << 8   ; 8.8: pixels in the high byte
        mov  word [hero_vx], 0
        mov  word [hero_vy], 0
        mov  byte [hero_hp], 1
        mov  byte [hero_on_ground], 0
        mov  byte [hero_facing], 0
        mov  byte [hero_stomp_chain], 0
        mov  word [hero_invuln], 0
        mov  byte [hero_dead], 0
        mov  byte [hero_jump_lock], 0
        mov  byte [hero_anim], 0
        ret


; ----------------------------------------------------------------------------
; HeroHeight
; Purpose : Height of Mario's body in pixels (16 Small, 32 Super).
; Inputs  : none        Outputs : AX = 16 or 32        Changes : AX, flags
; ----------------------------------------------------------------------------
HeroHeight:
        mov  ax, HERO_H_SMALL
        cmp  byte [hero_hp], 2
        jb   .done                  ; hero_hp = 1: Small
        mov  ax, HERO_H_SUPER
.done:
        ret


; ----------------------------------------------------------------------------
; HeroFeetPx
; Purpose : The whole-pixel part of hero_feet_y = the row just below the feet.
; Inputs  : none        Outputs : AX = 0..255        Changes : AX
; ----------------------------------------------------------------------------
HeroFeetPx:
        mov  al, [hero_feet_y+1]    ; high byte of the 8.8 number
        xor  ah, ah
        ret


; ----------------------------------------------------------------------------
; HeroBox
; Purpose : Gives the hitbox as four numbers, ready to push into RectOverlap
;           (used by the enemy module later).
; Inputs  : none
; Outputs : AX = left x (world)   BX = top y (signed, may be negative)
;           CX = width (12)       DX = height (16 or 32)
; Changes : AX, BX, CX, DX
; ----------------------------------------------------------------------------
HeroBox:
        call HeroFeetPx
        mov  bx, ax                 ; BX = feet
        call HeroHeight
        mov  dx, ax                 ; DX = height
        sub  bx, ax                 ; BX = top = feet - height
        mov  ax, [hero_x]
        add  ax, HB_OFF             ; AX = hitbox left edge
        mov  cx, HB_W
        ret


; ----------------------------------------------------------------------------
; UpdateHero
; Purpose : One game tick of Mario (SPEC section 8: "update Mario").
;           Order inside:  save previous feet, keys -> horizontal speed,
;           jump start / jump cut, gravity, move X, move Y (both with tile
;           collision), ground check, walk animation, pit check.
;           A dead hero (hero_dead = 1) is frozen: nothing is changed.
;           hero_prev_feet_y is saved here. hero_invuln is counted
;           down in CountTimers (rules.inc, frame step 6).
; Inputs  : the key table and the hero variables
; Outputs : hero_* variables updated
; Changes : no registers (flags only)
; Stack   : PUSHA at the top, POPA at .done.
; ----------------------------------------------------------------------------
UpdateHero:
        pusha
        cmp  byte [hero_dead], 0
        jne  .done                  ; dead: the death sequence (Module 15) takes over
        mov  ax, [hero_feet_y]      ; Module 11: feet at the START of this tick, for
        mov  [hero_prev_feet_y], ax ;   the stomp test (manual 5.6)
        call HeroInput              ; keys -> hero_vx and hero_facing
        call HeroJump               ; SPACE -> jump / jump cut
        call HeroGravity            ; hero_vy grows downwards every tick
        call HeroMoveX              ; move left/right, stopped by tiles
        call HeroMoveY              ; move up/down, stopped by tiles
        call HeroGroundProbe        ; standing on something?
        call HeroAnimate
        call HeroPitCheck
.done:
        popa
        ret


; ----------------------------------------------------------------------------
; HeroInput
; Purpose : Turns LEFT / RIGHT / LSHIFT into the new horizontal speed.
;           Speed limit: MAX_WALK, or MAX_RUN while LSHIFT is held.
;           * one direction held: speed up by WALK_ACCEL towards that side,
;             never beyond the limit. If Mario is still moving the OTHER way,
;             he brakes first (BRAKE = WALK_ACCEL + FRICTION per tick) until
;             he has turned around. hero_facing follows the held key.
;           * above the limit in the held direction (Shift let go while
;             running): FRICTION slows him gently down to the walking limit.
;           * no key, or LEFT and RIGHT together: FRICTION towards 0.
;           All speeds are signed 8.8, so compares are signed (jl, jg, ...).
;           Registers inside:  AX = speed,  BX = limit (negated for left),
;           CX = wanted direction (-1, 0, +1).
; Inputs  : key table, hero_vx
; Outputs : hero_vx, hero_facing
; Changes : no registers (flags only)
; Stack   : 3 pushes at the top, 3 pops at the bottom; IsKeyDown cleans its own.
; ----------------------------------------------------------------------------
HeroInput:
        push ax
        push bx
        push cx
        mov  bx, MAX_WALK           ; BX = speed limit this tick
        push word SC_LSHIFT
        call IsKeyDown
        test al, al
        jz   .limit_ok
        mov  bx, MAX_RUN            ; Shift held: running
.limit_ok:
        xor  cx, cx                 ; CX = wanted direction
        push word SC_LEFT
        call IsKeyDown
        test al, al
        jz   .not_left
        dec  cx                     ; left: -1
.not_left:
        push word SC_RIGHT
        call IsKeyDown
        test al, al
        jz   .not_right
        inc  cx                     ; right: +1 (both keys give 0)
.not_right:
        mov  ax, [hero_vx]
        test cx, cx
        jz   .coast                 ; no direction: friction
        js   .go_left
        ; ---- RIGHT ----
        mov  byte [hero_facing], 0
        cmp  ax, bx
        jl   .r_below               ; slower than the limit: speed up
        je   .store                 ; exactly at the limit: keep it
        sub  ax, FRICTION           ; faster than the limit: slow down gently ...
        cmp  ax, bx
        jge  .store
        mov  ax, bx                 ; ... but not below the limit
        jmp  .store
.r_below:
        test ax, ax
        js   .r_brake               ; still moving left: brake first
        add  ax, WALK_ACCEL
        cmp  ax, bx
        jle  .store
        mov  ax, bx                 ; do not overshoot the limit
        jmp  .store
.r_brake:
        add  ax, BRAKE
        jmp  .store
        ; ---- LEFT (mirror image, the limit is negative) ----
.go_left:
        mov  byte [hero_facing], 1
        neg  bx                     ; BX = -limit
        cmp  ax, bx
        jg   .l_above               ; not yet at the limit: speed up (more negative)
        je   .store
        add  ax, FRICTION           ; faster than the limit: slow down gently
        cmp  ax, bx
        jle  .store
        mov  ax, bx
        jmp  .store
.l_above:
        test ax, ax
        jg   .l_brake               ; still moving right: brake first
        sub  ax, WALK_ACCEL
        cmp  ax, bx
        jge  .store
        mov  ax, bx
        jmp  .store
.l_brake:
        sub  ax, BRAKE
        jmp  .store
        ; ---- no key: friction pulls the speed to exactly 0 ----
.coast:
        test ax, ax
        jz   .store
        js   .c_neg
        sub  ax, FRICTION           ; moving right
        jns  .store
        xor  ax, ax                 ; would cross zero: stop
        jmp  .store
.c_neg:
        add  ax, FRICTION           ; moving left
        js   .store
        xor  ax, ax
.store:
        mov  [hero_vx], ax
        pop  cx
        pop  bx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; HeroJump
; Purpose : SPACE held, Mario on the ground and no jump lock -> start a jump
;           (hero_vy = JUMP_VEL) and set the lock, so that holding SPACE does
;           not make him bounce again when he lands (press again to re-jump).
;           SPACE released after a jump -> remove the lock and, if Mario is
;           still rising faster than JUMP_CUT, cut the speed to JUMP_CUT: a
;           short tap gives a small hop, holding gives the full jump.
;           (The cut happens only on the release of a jump, so a stomp bounce
;           from Module 11 is never cut.)
; Inputs  : key table, hero_on_ground, hero_jump_lock, hero_vy
; Outputs : hero_vy, hero_on_ground, hero_jump_lock
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
HeroJump:
        push ax
        push word SC_SPACE
        call IsKeyDown
        test al, al
        jz   .released
        cmp  byte [hero_jump_lock], 0
        jne  .done                  ; SPACE still held from the last jump
        cmp  byte [hero_on_ground], 0
        je   .done                  ; in the air: no jump
        mov  word [hero_vy], JUMP_VEL
        mov  byte [hero_on_ground], 0
        mov  byte [hero_jump_lock], 1
        jmp  .done
.released:
        cmp  byte [hero_jump_lock], 0
        je   .done                  ; nothing to cut
        mov  byte [hero_jump_lock], 0
        cmp  word [hero_vy], JUMP_CUT
        jge  .done                  ; not rising faster than the cut speed (signed)
        mov  word [hero_vy], JUMP_CUT
.done:
        pop  ax
        ret


; ----------------------------------------------------------------------------
; HeroGravity
; Purpose : hero_vy := hero_vy + GRAVITY, but never faster than MAX_FALL.
;           (signed compare: rising speeds are negative numbers)
; Inputs  : hero_vy        Outputs : hero_vy        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
HeroGravity:
        push ax
        mov  ax, [hero_vy]
        add  ax, GRAVITY
        cmp  ax, MAX_FALL
        jle  .store
        mov  ax, MAX_FALL
.store:
        mov  [hero_vy], ax
        pop  ax
        ret


; ----------------------------------------------------------------------------
; HeroGroundProbe
; Purpose : Decides hero_on_ground for this tick. Mario is on the ground if
;           he is not rising (hero_vy >= 0) and the row just below his feet
;           is solid under his left or right foot. Standing also zeroes the
;           fall speed and the feet fraction so he stays exactly on the tile.
;           Standing resets the stomp chain (SPEC data: hero_stomp_chain).
; Inputs  : hero variables        Outputs : hero_on_ground (and see above)
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
HeroGroundProbe:
        push ax
        mov  byte [hero_on_ground], 0
        cmp  word [hero_vy], 0
        jl   .done                  ; rising: certainly not standing
        call HeroFeetPx
        push ax                     ; py = row just below the feet
        call HeroRowBlocked
        jnc  .done                  ; free below: in the air
        mov  byte [hero_on_ground], 1
        mov  byte [hero_stomp_chain], 0
        mov  word [hero_vy], 0
        mov  byte [hero_feet_y], 0  ; fraction of the feet = 0
.done:
        pop  ax
        ret


; ----------------------------------------------------------------------------
; HeroAnimate
; Purpose : hero_anim counts ticks while Mario moves on the ground (it is the
;           clock of the walk animation); it is 0 when he stands or is in the air.
; Inputs  : hero_on_ground, hero_vx        Outputs : hero_anim
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
HeroAnimate:
        cmp  byte [hero_on_ground], 0
        je   .reset
        cmp  word [hero_vx], 0
        je   .reset
        inc  byte [hero_anim]
        ret
.reset:
        mov  byte [hero_anim], 0
        ret


; ----------------------------------------------------------------------------
; HeroPitCheck
; Purpose : Sets hero_dead = 1 when the TOP of Mario's body is at or below
;           PIT_Y (192): he has completely fallen out of the visible level.
;           Only the flag is set here; the death sequence is Module 15.
; Inputs  : hero variables        Outputs : hero_dead
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
HeroPitCheck:
        push ax
        push bx
        call HeroFeetPx
        mov  bx, ax
        call HeroHeight
        sub  bx, ax                 ; BX = y of the top of the body
        cmp  bx, PIT_Y
        jl   .done                  ; signed: the top may be negative (above screen)
        mov  byte [hero_dead], 1
.done:
        pop  bx
        pop  ax
        ret


; ----------------------------------------------------------------------------
; DrawHero
; Purpose : Draws Mario into the frame buffer at screen x = hero_x - camera_x,
;           y = feet - sprite height. Picture choice:
;             Super (hero_hp = 2)    spr_super_stand with SPR_TALL (the only
;                                    Super picture so far)
;             Small, in the air      spr_hero_jump
;             Small, moving on floor spr_hero_walk and spr_hero_stand take
;                                    turns every WALK_ANIM_BIT ticks (hero_anim)
;             Small, standing        spr_hero_stand
;           SPR_MIRROR while hero_facing = 1.
;           SPR_DITHER on every second blink period while hero_invuln > 0.
;           Registers inside:  BX = y, CX = x, SI = picture, DX = flags.
; Inputs  : hero variables, camera_x        Outputs : pixels in the frame buffer
; Changes : no registers (flags only)
; Stack   : PUSHA at the top, POPA at the bottom; 4 pushes for DrawSprite.
; ----------------------------------------------------------------------------
DrawHero:
        pusha
        call HeroFeetPx
        mov  bx, ax                 ; BX = feet
        call HeroHeight
        sub  bx, ax                 ; BX = top of the sprite
        mov  cx, [hero_x]
        sub  cx, [camera_x]         ; CX = screen x (may be -2 or -1 at the edge)
        xor  dx, dx                 ; DX = sprite flags
        cmp  byte [hero_facing], 0
        je   .facing_ok
        or   dl, SPR_MIRROR
.facing_ok:
        cmp  byte [hero_hp], 2
        jb   .small
        mov  si, spr_super_stand
        or   dl, SPR_TALL
        jmp  .blink
.small:
        mov  si, spr_hero_jump
        cmp  byte [hero_on_ground], 0
        je   .blink                 ; in the air
        mov  si, spr_hero_stand
        cmp  word [hero_vx], 0
        je   .blink                 ; standing still
        test byte [hero_anim], WALK_ANIM_BIT
        jnz  .blink                 ; second half of the cycle: stand picture
        mov  si, spr_hero_walk
.blink:
        cmp  word [hero_invuln], 0
        je   .draw
        test byte [hero_invuln], BLINK_BIT
        jz   .draw
        or   dl, SPR_DITHER         ; half-transparent on every second period
.draw:
        push cx                     ; x
        push bx                     ; y
        push si                     ; bitmap address
        push dx                     ; flags
        call DrawSprite
        popa
        ret
