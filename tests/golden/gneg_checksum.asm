; gneg_checksum -- the flipped-byte negative (D33).
; The checked-in .hex is g001's image with ONE code byte changed (instruction 0's
; immediate low byte 05 -> 06). The header still carries g001's checksum, so the
; loader MUST reject with the rule-6 code (ODI_BC_ERR_LOAD_SUM, 0x86) and the ctx
; MUST never enter run state. The .asm here is the intended source only -- the
; gate compares .hex files, not this file, for this case.
0  LOAD r0, 6
1  LOAD r1, 1
2  CMP  r0, 0
3  JZ   6
4  ARI  r0, r1, SUB
5  JMP  2
6  SIG  1, 0, r0
7  HALT
