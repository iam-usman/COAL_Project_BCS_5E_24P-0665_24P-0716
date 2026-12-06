; ============================================================================
;  camera.inc  -  Horizontal scrolling camera                       (Module 6)
;
;  camera_x = world x of the LEFT edge of the screen (whole pixels).
;  DrawMap(camera_x) and the hero drawing subtract it: screen_x = world_x - camera_x.
;
;  THE RULE (one line):
;      camera_x := min( CAM_MAX , max( camera_x , hero_x - CAM_HERO_X ) )
;  where CAM_HERO_X = 152, so the middle of the hero (hero_x + 8) sits on
;  screen column 160, the middle of the 320-pixel screen.
;
;  What that means in play:
;    * While the hero is left of the middle of the screen the camera stands
;      still (max keeps camera_x), so at the level start Mario walks from the
;      left towards the middle first.
;    * When the hero passes the middle, the camera moves with him and he
;      stays on the middle column.
;    * The camera NEVER moves back to the left (like Mario): "max" can only
;      raise camera_x. The hero can walk back left, but only until he touches
;      the left screen edge (UpdateHero enforces that wall).
;    * camera_x starts at 0 and can only grow, so it is never below 0. The
;      "min" keeps it at CAM_MAX = 640 (the last position that still shows
;      only level, 640 + 320 = 960). At the end of the level the hero walks
;      on to the right edge of the screen while the camera stands still.
;  The numbers are signed 16-bit; hero_x - 152 is negative near the level
;  start, which simply loses against camera_x >= 0 in the comparison.
; ============================================================================

CAM_HERO_X      equ SCREEN_W/2 - TILE_SIZE/2    ; 152 = hero's left edge when scrolling


; ----------------------------------------------------------------------------
; InitCamera
; Purpose : Puts the camera at the start of the level (camera_x = 0).
; Inputs  : none        Outputs : none        Changes : no registers (flags only)
; ----------------------------------------------------------------------------
InitCamera:
        mov  word [camera_x], 0
        ret


; ----------------------------------------------------------------------------
; UpdateCamera
; Purpose : Applies the rule from the top of this file once per frame. Call it
;           AFTER UpdateHero (frame order: hero first, then camera).
; Inputs  : hero_x, camera_x (variables)
; Outputs : camera_x updated, always inside 0 .. CAM_MAX
; Changes : no registers (flags only)
; ----------------------------------------------------------------------------
UpdateCamera:
        push ax
        mov  ax, [hero_x]
        sub  ax, CAM_HERO_X         ; where the camera WOULD like to be
        cmp  ax, [camera_x]
        jle  .done                  ; not further right than now: never scroll back
        cmp  ax, CAM_MAX
        jle  .store
        mov  ax, CAM_MAX            ; never beyond the end of the level
.store:
        mov  [camera_x], ax
.done:
        pop  ax
        ret
