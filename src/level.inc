; ============================================================================
;  level.inc  -  Level 1-1 tile map, 60 x 12 tiles                  (Module 3)
;
;  One character per tile.  '.' = sky (code 0); other symbols are the tile code
;  written as a hex digit.  DecodeHex turns the text into real byte codes once,
;  at program start, so in memory this is an ordinary byte table.
;
;    .=sky  1=ground  2=brick  3=? coin  4=? mushroom  5=empty block
;    6,7=pipe top left/right   8,9=pipe body left/right
;    A=stair block  B=coin  C=flag pole
;
;  Row 0 is the HUD strip. Ground is rows 10-11, Mario stands on row 9.
;  Columns:  0         1         2         3         4         5
;            012345678901234567890123456789012345678901234567890123456789
; ============================================================================
map_orig:                               ; ORIGINAL map: never modified after start
        db "............................................................"      ; row  0
        db "............................................................"      ; row  1
        db ".........................................................C.."      ; row  2
        db ".........................................................C.."      ; row  3
        db ".........................................................C.."      ; row  4
        db "..........4..2223222.......3....BBB....3.....22422.......C.."      ; row  5
        db ".....................................................A...C.."      ; row  6
        db "......................BBBB......222.67...BBB........AA...C.."      ; row  7
        db ".............................67.....89.............AAA...C.."      ; row  8
        db ".............................89.....89............AAAA...A.."      ; row  9
        db "11111111111111111111111..1111111111111111...1111111111111111"      ; row 10
        db "11111111111111111111111..1111111111111111...1111111111111111"      ; row 11
