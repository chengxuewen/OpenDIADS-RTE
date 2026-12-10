; g003 -- multi-pass persistence (D32).
; .in: S[0]=0. The program accumulates S[0] by 5 every pass, so the SIGNAL array
; persists across passes: after pass 1 S[0]=5, after pass 2 S[0]=10.
; A fresh ctx (control run) ends at S[0]=5 -- proving the 10 came from the persisted
; array, not from a double execution inside one pass.
; Register persistence is asserted by the harness directly (it reads ctx->reg between
; passes -- the ctx read primitive): r0 keeps its pass-1 value at pass-2 entry.
0  LOAD r1, 5
1  SIG  0, 0, r0         ; r0 <- S[0]
2  ARI  r0, r1, ADD      ; r0 <- S[0] + 5
3  SIG  1, 0, r0         ; S[0] <- r0
4  HALT