; fade_apply: the inner loop of lib/fade.c. Writes the 256 palette colours of the snapshot (_fade_snap) scaled
; through the table row (_fade_scl + level * 16) to the PPU palette at $5000. fade_mask = 0 darkens (colour * level),
; 15 lightens (complement in, complement out). About 22k cycles.
        .export _fade_apply, _fade_level_arg, _fade_mask_arg
        .import _fade_snap, _fade_scl
        .importzp ptr1, tmp1, tmp2
        .include "konsol.inc"

        .bss
_fade_level_arg: .res 1
_fade_mask_arg:  .res 1

        .code
        .macro FADE_PAGE snapaddr
        .local @l
        ldx #0
@l:     lda snapaddr,x          ; low byte: GGGGBBBB
        lsr a
        lsr a
        lsr a
        lsr a
        eor tmp2
        tay
        lda (ptr1),y
        eor tmp2
        asl a
        asl a
        asl a
        asl a
        sta tmp1
        lda snapaddr,x
        and #$0F
        eor tmp2
        tay
        lda (ptr1),y
        eor tmp2
        ora tmp1
        sta PPU_VDATA
        lda snapaddr+1,x        ; high byte: ----RRRR
        and #$0F
        eor tmp2
        tay
        lda (ptr1),y
        eor tmp2
        sta PPU_VDATA
        inx
        inx
        bne @l
        .endmacro

_fade_apply:
        lda _fade_level_arg     ; row = _fade_scl + level * 16
        lsr a
        lsr a
        lsr a
        lsr a
        sta ptr1+1              ; level >> 4 (0 or 1)
        lda _fade_level_arg
        asl a
        asl a
        asl a
        asl a
        clc
        adc #<_fade_scl
        sta ptr1
        lda ptr1+1
        adc #>_fade_scl
        sta ptr1+1
        lda _fade_mask_arg
        sta tmp2
        lda #0
        sta PPU_VADDR_L
        lda #$50
        sta PPU_VADDR_H
        FADE_PAGE _fade_snap
        FADE_PAGE _fade_snap+256
        rts
