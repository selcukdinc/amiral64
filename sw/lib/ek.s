; k_ek_yukle: reads the game's extra data (segment EKDATA, game_c_ek.cfg) from the cartridge into $B000...
; Call it first thing in main: the boot ROM's loader leaves the cartridge port right after the game, where
; tools/mkcart.py put the extra data block (raw or packed). The work is done by the boot ROM, API $FFF3.
        .export _k_ek_yukle, _k_ek_imza
        .import __EKDATA_RUN__

; a first byte, so the segment (and its size symbols) exists even when a game has no extra data yet
        .segment "EKDATA"
_k_ek_imza:
        .byte 'E'

        .code
_k_ek_yukle:
        lda #<__EKDATA_RUN__
        ldx #>__EKDATA_RUN__
        jmp $FFF3
