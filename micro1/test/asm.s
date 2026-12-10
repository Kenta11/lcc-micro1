START:  ADD 1, 5
        ADD 2, (3)
        ADD 0, 7(1)
        SUB 3, 255
        AND 1, 0(2)
        OR 2, 9(3)
        XOR 3, (1)
        MULT 1, 10
        DIV 2, (3)
        CMP 0, 1(1)
        EX 0, X"81(0)
        EX 1, 12(2)
        LC 2, 69
        LC 3, 255
        PUSH 1, 4
        POP 0, 4
        SL 1, 3
        SA 2, -5
        SC 3, 7
        BIX 1, 0
        BIX 2, -3
        LEA 1, 5(2)
        LEA 0, -128(3)
        LX 2, 127(1)
        STX 3, -1(2)
        STX 1, (2)
        L 1, DATA
        ST 2, DATA
        LA 3, *+4
        LA 0, *-3
        BDIS *+2
        BP NEXT
        BZ NEXT
        BM START
        BC NEXT
        BNP NEXT
        BNZ NEXT
        BNM START
        BNC NEXT
        B NEXT
        BI NEXT
        BSR NEXT
        RIO CR
        RIO 255
        WIO LPT
        WIO 3
        RET
        NOP
NEXT:   HLT
DATA:   DC 1234
        DC -1
        DC X"BEEF
        DC O"777
        DC B"1010
        DC ' A
        DC NEXT
        DS 3
