; g002 -- signal read + write (R-10). dir=0 and dir=1 in one frame.
; .in: S[0]=100, S[3]=0, S[5]=77.  S[5] is a dead slot (read-only canary).
0  SIG  0, 0, r0         ; r0 <- S[0]      (read, 100)
1  LOAD r1, 7
2  ARI  r0, r1, ADD      ; r0 <- 107
3  SIG  1, 3, r0         ; S[3] <- 107     (write)
4  SIG  0, 5, r1         ; r1 <- S[5]      (read, 77)
5  SIG  1, 4, r1         ; S[4] <- 77      (write)
6  HALT
