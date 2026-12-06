; ============================================================================
;  enemies.inc  -  Goombas, Koopas, shells: table, movement, drawing  (Module 11)
;
;  RECORD (ENEMY_SIZE = 12 bytes, offsets EN_* in constants.inc, SPEC section 6)
;    type  : ET_NONE 0, ET_GOOMBA 1, ET_KOOPA 2, ET_SHELL 3
;    state : ES_INACTIVE 0 (stands still until it is near the screen)
;            ES_WALK 1  ES_FLAT 2 (squashed Goomba, timer = frames left)
;            ES_SHELL_STILL 3  ES_SHELL_SLIDE 4   (shells: timer = grace frames
;            in which the shell ignores Mario, so a kick cannot hurt him)
;    x     : whole world pixels (signed word) + fraction in byte EN_XF
;    y     : unsigned 8.8, TOP edge (high byte = pixel row)
;    vx,vy : signed 8.8
;  The same record layout is used for the items (items.inc), so the movement
;  procedures below (BodyMoveX / BodyMoveY) move mushrooms as well.
;
;  STATE MACHINE (who changes what)
;    INACTIVE --screen_x < 336--> WALK (vx = -speed, walking left)
;    WALK  --stomped, Goomba--> FLAT (30 frames, then the record is freed)
;    WALK  --stomped, Koopa---> SHELL_STILL (grace 8)
;    SHELL_STILL --kicked--> SHELL_SLIDE (grace 8, vx = +-3.0 away from Mario)
;    SHELL_SLIDE --stomped--> SHELL_STILL (grace 8)
;
;  HOW A BODY MOVES (16 x 16 box, EN_X / EN_Y = top-left corner)
;    Sideways: one pixel at a time. Before each pixel the column just in
;    front of the box (x+16 going right, x-1 going left) is tested at its top
;    row and bottom row (y, y+15) with TileSolid. Solid -> vx is negated (the
;    body turns) and the rest of the move is dropped. A body with the
;    "ledge guard" (Koopa) also turns when it stands on the ground and the
;    tile under that front column is NOT solid (platform edge).
;    Vertical: if the row under the feet (y+16) is solid under the left or
;    right foot the body stands (vy = 0). Otherwise vy grows by GRAVITY (max
;    MAX_FALL) and the body falls pixel by pixel until it lands.
;    The removal rules (pit, left of the camera) are in UpdateOneEnemy.
; ============================================================================

KOOPA_ART_LEFT  equ 1               ; 1 = the Koopa bitmaps look LEFT (the eye is on
                                    ; the left of the head); set to 0 if they look right
ENEMY_START_Y   equ 9*TILE_SIZE     ; top y of an enemy standing on the ground
ENEMY_START_N   equ 6               ; entries in enemy_starts


; ----------------------------------------------------------------------------
; InitEnemies
; Purpose : Clears the enemy table and writes the six start records of Level
;           1-1 (type + column from enemy_starts). All start INACTIVE, y = 144.
;           Call at every level start / restart.
; Inputs  : none        Outputs : enemy_table        Changes : no registers
; ----------------------------------------------------------------------------
InitEnemies:
        pusha
        push es
        push ds
        pop  es                     ; ES = DS for STOSW
        cld
        mov  di, enemy_table
        mov  cx, MAX_ENEMIES*ENEMY_SIZE/2
        xor  ax, ax
        rep  stosw                  ; every record zero = ET_NONE
        mov  si, enemy_starts
        mov  di, enemy_table
        mov  cx, ENEMY_START_N
.next:
        lodsb                       ; type
        mov  [di+EN_TYPE], al
        lodsb                       ; column
        xor  ah, ah
        shl  ax, 4                  ; column * 16 = world x
        mov  [di+EN_X], ax
        mov  word [di+EN_Y], ENEMY_START_Y << 8
        add  di, ENEMY_SIZE
        dec  cx
        jnz  .next
        pop  es
        popa
        ret


; ----------------------------------------------------------------------------
; EnemyBump(ptr)
; Purpose : A walker turns around when it runs into another walker or into a
;           still shell. "Runs into" = the boxes overlap AND the other one is
;           in front (its x is on the side the walker moves to). Boxes that
;           overlap while moving apart are ignored, so nobody gets stuck.
;           A sliding shell is not an obstacle (it kills, see combat.inc).
; Inputs  : [bp+4] = record address of the walker
; Outputs : EN_VX negated when it bumped        Changes : no registers
; ----------------------------------------------------------------------------
EnemyBump:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+4]
        mov  di, enemy_table
        mov  cx, MAX_ENEMIES
.loop:
        cmp  di, si
        je   .next                  ; not itself
        cmp  byte [di+EN_TYPE], ET_NONE
        je   .next
        mov  al, [di+EN_STATE]
        cmp  al, ES_WALK
        je   .candidate
        cmp  al, ES_SHELL_STILL
        jne  .next
.candidate:
        mov  ax, [di+EN_X]
        sub  ax, [si+EN_X]          ; > 0: the other one is on my right
        cmp  word [si+EN_VX], 0
        jl   .going_left
        test ax, ax
        jle  .next                  ; I go right, it is not on my right
        jmp  .check
.going_left:
        test ax, ax
        jge  .next
.check:
        push si
        push di
        call EnemiesOverlap
        jnc  .next
        neg  word [si+EN_VX]        ; turn around
        mov  byte [si+EN_XF], 0
        jmp  .done
.next:
        add  di, ENEMY_SIZE
        dec  cx
        jnz  .loop
.done:
        popa
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; UpdateOneEnemy(ptr)
; Purpose : One frame of one enemy record (state machine at the top of the
;           file). Then the removal rules: y >= PIT_Y (fell out of the map) or
;           more than DESPAWN_LEFT pixels left of the camera -> ET_NONE.
; Inputs  : [bp+4] = record address
; Outputs : the record        Changes : no registers
; ----------------------------------------------------------------------------
UpdateOneEnemy:
        push bp
        mov  bp, sp
        pusha
        mov  si, [bp+4]
        mov  al, [si+EN_STATE]
        cmp  al, ES_INACTIVE
        je   .inactive
        cmp  al, ES_WALK
        je   .walk
        cmp  al, ES_FLAT
        je   .flat
        cmp  al, ES_SHELL_STILL
        je   .still
        cmp  al, ES_SHELL_SLIDE
        je   .slide
        jmp  .done
.inactive:
        mov  ax, [si+EN_X]
        sub  ax, [camera_x]         ; screen_x
        cmp  ax, SCREEN_W+ACTIVATE_DIST
        jge  .done                  ; still too far right: stand still
        mov  byte [si+EN_STATE], ES_WALK
        mov  word [si+EN_VX], -GOOMBA_SPD
        cmp  byte [si+EN_TYPE], ET_KOOPA
        jne  .done
        mov  word [si+EN_VX], -KOOPA_SPD
        jmp  .done                  ; it starts walking next frame
.walk:
        xor  ax, ax                 ; ledge guard only for the Koopa
        cmp  byte [si+EN_TYPE], ET_KOOPA
        jne  .guard_set
        mov  ax, 1
.guard_set:
        push si
        push ax
        call BodyMoveX
        push si
        call EnemyBump
        push si
        call BodyMoveY
        jmp  .limits
.flat:
        dec  byte [si+EN_TIMER]
        jnz  .done
        mov  byte [si+EN_TYPE], ET_NONE     ; squash time over
        jmp  .done
.still:
        cmp  byte [si+EN_TIMER], 0
        je   .still_grace_done
        dec  byte [si+EN_TIMER]
.still_grace_done:
        push si
        call BodyMoveY
        jmp  .limits
.slide:
        cmp  byte [si+EN_TIMER], 0
        je   .slide_grace_done
        dec  byte [si+EN_TIMER]
.slide_grace_done:
        push si
        push word 0                 ; no ledge guard: a shell falls off ledges
        call BodyMoveX              ; a wall makes it bounce (vx negated)
        push si
        call BodyMoveY
.limits:
        cmp  byte [si+EN_Y+1], PIT_Y
        jae  .remove                ; fell below the map
        mov  ax, [si+EN_X]
        sub  ax, [camera_x]
        cmp  ax, -DESPAWN_LEFT
        jge  .done                  ; (signed) still close enough
.remove:
        mov  byte [si+EN_TYPE], ET_NONE
.done:
        popa
        pop  bp
        ret  2


; ----------------------------------------------------------------------------
; UpdateEnemies      (frame order step 4, enemy part)
; Purpose : Calls UpdateOneEnemy for every used record, then advances the
;           walk-animation clock enemy_anim.
; Inputs  : enemy_table        Outputs : enemy_table, enemy_anim
; Changes : no registers
; ----------------------------------------------------------------------------
UpdateEnemies:
        pusha
        mov  si, enemy_table
        mov  cx, MAX_ENEMIES
.loop:
        cmp  byte [si+EN_TYPE], ET_NONE
        je   .next
        push si
        call UpdateOneEnemy
.next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .loop
        inc  byte [enemy_anim]
        popa
        ret


; ----------------------------------------------------------------------------
; DrawEnemies      (frame order step 9, after the items)
; Purpose : Draws every used record whose screen_x (= x - camera_x) is
;           inside -16 < screen_x < 320.
;             Goomba walking : spr_goomba_a / _b, swapping every 8 frames
;             Goomba flat    : spr_goomba_flat
;             Koopa walking  : spr_koopa_a / _b, mirrored to face its direction
;                              (KOOPA_ART_LEFT says which way the art looks)
;             shells         : spr_shell
;           Registers inside: SI = record, AX = screen x, BX = y, DX = flags,
;           DI = bitmap address, CX = loop counter.
; Inputs  : enemy_table, camera_x, enemy_anim        Changes : no registers
; ----------------------------------------------------------------------------
DrawEnemies:
        pusha
        mov  si, enemy_table
        mov  cx, MAX_ENEMIES
.loop:
        cmp  byte [si+EN_TYPE], ET_NONE
        je   .next
        mov  ax, [si+EN_X]
        sub  ax, [camera_x]         ; screen x
        cmp  ax, -TILE_SIZE
        jle  .next
        cmp  ax, SCREEN_W
        jge  .next
        mov  bl, [si+EN_Y+1]
        xor  bh, bh                 ; BX = y
        xor  dx, dx                 ; DX = flags
        mov  dl, [enemy_anim]
        and  dl, 8                  ; DL = 0 or 8: picks picture a or b
        mov  al, [si+EN_TYPE]
        cmp  al, ET_KOOPA
        je   .koopa
        cmp  al, ET_SHELL
        je   .shell
        mov  di, spr_goomba_a       ; ---- Goomba ----
        test dl, dl
        jz   .goomba_pic
        mov  di, spr_goomba_b
.goomba_pic:
        cmp  byte [si+EN_STATE], ES_FLAT
        jne  .goomba_flags
        mov  di, spr_goomba_flat
.goomba_flags:
        xor  dx, dx                 ; Goomba is symmetric: no mirror
        jmp  .draw
.koopa:
        mov  di, spr_koopa_a
        test dl, dl
        jz   .koopa_dir
        mov  di, spr_koopa_b
.koopa_dir:
        xor  dx, dx
        cmp  word [si+EN_VX], 0
        jl   .koopa_left
        mov  dx, KOOPA_ART_LEFT*SPR_MIRROR      ; going right
        jmp  .draw
.koopa_left:
        mov  dx, (1-KOOPA_ART_LEFT)*SPR_MIRROR  ; going left
        jmp  .draw
.shell:
        mov  di, spr_shell
        xor  dx, dx
.draw:
        mov  ax, [si+EN_X]          ; (AX was overwritten by the type test)
        sub  ax, [camera_x]
        push ax
        push bx
        push di
        push dx
        call DrawSprite
.next:
        add  si, ENEMY_SIZE
        dec  cx
        jnz  .loop
        popa
        ret


; ---- data used only by this module ----------------------------------------
; Level 1-1 start positions (SPEC section 9): type, column. 1 = Goomba, 2 = Koopa.
enemy_starts    db ET_GOOMBA, 18
                db ET_GOOMBA, 26
                db ET_KOOPA,  31
                db ET_GOOMBA, 34
                db ET_KOOPA,  46
                db ET_GOOMBA, 48
