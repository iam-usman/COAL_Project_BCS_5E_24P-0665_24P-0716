; ============================================================================
;  font.inc  -  The 8 x 8 pixel font for the HUD and the screens     (Module 13)
;
;  HOW A CHARACTER IS STORED AND DRAWN
;    Every character is 8 bytes = 8 pixel rows, top row first.
;    One byte = one row: bit 7 is the LEFT pixel, bit 0 the right pixel.
;    A bit that is 1 is painted in the text colour, a bit that is 0 is left
;    alone (transparent). Example, the digit '1':
;         010h = 00010000 -> ...#....      (the row bytes are written in hex,
;         030h = 00110000 -> ..##....       one line per character, so you
;         ...                                can still read the shape)
;    The letters are 5 pixels wide (columns 1..5) and the hearts 7 wide, so
;    neighbouring characters (8 pixels apart) never touch.
;    Order in the table (this order is the character INDEX used by DrawChar):
;       0..9   digits '0'..'9'            36..41  ' ' '-' ':' '!' 'x' '>'
;       10..35 letters 'A'..'Z'           42 = filled heart   43 = empty heart
;    Hearts are asked for with the character codes FONT_HEART_FULL (1) and
;    FONT_HEART_EMPTY (2) (see hud.inc).
; ============================================================================
font_data:
        db 038h,044h,04Ch,054h,064h,044h,038h,000h   ; '0'
        db 010h,030h,010h,010h,010h,010h,038h,000h   ; '1'
        db 038h,044h,004h,008h,010h,020h,07Ch,000h   ; '2'
        db 078h,004h,004h,038h,004h,004h,078h,000h   ; '3'
        db 008h,018h,028h,048h,07Ch,008h,008h,000h   ; '4'
        db 07Ch,040h,078h,004h,004h,044h,038h,000h   ; '5'
        db 018h,020h,040h,078h,044h,044h,038h,000h   ; '6'
        db 07Ch,004h,008h,010h,020h,020h,020h,000h   ; '7'
        db 038h,044h,044h,038h,044h,044h,038h,000h   ; '8'
        db 038h,044h,044h,03Ch,004h,008h,030h,000h   ; '9'
        db 038h,044h,044h,07Ch,044h,044h,044h,000h   ; 'A'
        db 078h,044h,044h,078h,044h,044h,078h,000h   ; 'B'
        db 038h,044h,040h,040h,040h,044h,038h,000h   ; 'C'
        db 078h,044h,044h,044h,044h,044h,078h,000h   ; 'D'
        db 07Ch,040h,040h,078h,040h,040h,07Ch,000h   ; 'E'
        db 07Ch,040h,040h,078h,040h,040h,040h,000h   ; 'F'
        db 038h,044h,040h,05Ch,044h,044h,03Ch,000h   ; 'G'
        db 044h,044h,044h,07Ch,044h,044h,044h,000h   ; 'H'
        db 038h,010h,010h,010h,010h,010h,038h,000h   ; 'I'
        db 01Ch,008h,008h,008h,008h,048h,030h,000h   ; 'J'
        db 044h,048h,050h,060h,050h,048h,044h,000h   ; 'K'
        db 040h,040h,040h,040h,040h,040h,07Ch,000h   ; 'L'
        db 044h,06Ch,054h,054h,044h,044h,044h,000h   ; 'M'
        db 044h,064h,054h,04Ch,044h,044h,044h,000h   ; 'N'
        db 038h,044h,044h,044h,044h,044h,038h,000h   ; 'O'
        db 078h,044h,044h,078h,040h,040h,040h,000h   ; 'P'
        db 038h,044h,044h,044h,054h,048h,034h,000h   ; 'Q'
        db 078h,044h,044h,078h,050h,048h,044h,000h   ; 'R'
        db 03Ch,040h,040h,038h,004h,004h,078h,000h   ; 'S'
        db 07Ch,010h,010h,010h,010h,010h,010h,000h   ; 'T'
        db 044h,044h,044h,044h,044h,044h,038h,000h   ; 'U'
        db 044h,044h,044h,044h,044h,028h,010h,000h   ; 'V'
        db 044h,044h,044h,054h,054h,06Ch,044h,000h   ; 'W'
        db 044h,044h,028h,010h,028h,044h,044h,000h   ; 'X'
        db 044h,044h,028h,010h,010h,010h,010h,000h   ; 'Y'
        db 07Ch,004h,008h,010h,020h,040h,07Ch,000h   ; 'Z'
        db 000h,000h,000h,000h,000h,000h,000h,000h   ; ' '
        db 000h,000h,000h,07Ch,000h,000h,000h,000h   ; '-'
        db 000h,010h,010h,000h,010h,010h,000h,000h   ; ':'
        db 010h,010h,010h,010h,010h,000h,010h,000h   ; '!'
        db 000h,000h,044h,028h,010h,028h,044h,000h   ; 'x'
        db 020h,010h,008h,004h,008h,010h,020h,000h   ; '>'
        db 06Ch,0FEh,0FEh,0FEh,07Ch,038h,010h,000h   ; HEART_FULL
        db 06Ch,092h,082h,082h,044h,028h,010h,000h   ; HEART_EMPTY
        db 000h,010h,010h,07Ch,010h,010h,000h,000h   ; '+'   (index 44)
        db 000h,000h,07Ch,000h,07Ch,000h,000h,000h   ; '='   (index 45)
        db 028h,028h,07Ch,028h,07Ch,028h,028h,000h   ; '#'   (index 46)
        db 010h,010h,010h,010h,010h,010h,010h,000h   ; '|'   (index 47)
        db 000h,000h,000h,000h,000h,018h,008h,010h   ; ','   (index 48)
