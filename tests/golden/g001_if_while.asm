; g001 -- if/while control flow (R-3). Contract section 8 verbatim.
; ST:  i := 5; while i <> 0 do i := i - 1; end_while; S[0] := i;
; v1 CMP sets only Z, so this is an equality loop; i > 0 needs v2
0  LOAD r0, 5            ; counter
1  LOAD r1, 1            ; decrement step
2  CMP  r0, 0            ; Z <- (r0 == 0)
3  JZ   6                ; leave the loop when the counter hits zero
4  ARI  r0, r1, SUB      ; r0 <- r0 - 1
5  JMP  2                ; back to the test
6  SIG  1, 0, r0         ; S[0] <- r0   (write)
7  HALT
