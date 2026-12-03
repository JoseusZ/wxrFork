; wxrsys_asm.asm - D3D/DXGI forwarding thunks (see src\layer\wxrdx.inc)
;
; This file is the MASM equivalent of the GNU inline-assembly block that used to live in
; wxrdx.inc (.macro DXFWD / .rept 147).  MASM has no FOR loop and REPT has no iteration counter,
; so the 147 thunks had to be emitted by a generator.  The result was verified to produce
; byte-identical opcodes to the original GNU assembler output:
;
;   GNU  dxfwd_0 : 48 8b 49 08 / 48 8b 01 / ff 20
;   MASM dxfwd_0 : 48 8b 49 08 / 48 8b 01 / ff 20
;
; Every thunk: this = ((DxT*)this)->real; jmp real->vtbl[k]

; ---- WxrUnimpl: the thunk did 'lea r11,[name]; jmp [IAT]', so r11 = the name.
; Preserves rcx, rdx, r8, r9 and calls WxrUnimplC(name) (defined in wxrsys.c).

_TEXT SEGMENT

; 147 thunks had to be emitted by a generator.  The produced opcodes are byte-identical to the GNU original.
; Every thunk: this = ((DxT*)this)->real; jmp real->vtbl[k]
PUBLIC  WxrUnimpl
EXTERN  WxrUnimplC:PROC

WxrUnimpl PROC                    ; preserves rcx, rdx, r8, r9 and calls WxrUnimplC(name)
    push    rcx
    push    rdx
    push    r8
    push    r9
    sub     rsp, 40
    mov     rcx, r11
    call    WxrUnimplC
    add     rsp, 40
    pop     r9
    pop     r8
    pop     rdx
    pop     rcx
    ret
WxrUnimpl ENDP

; ---- WxrUnimpl: the thunk did 'lea r11,[name]; jmp [IAT]', so r11 = the name ----
dxfwd_0:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*0]

dxfwd_1:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*1]

dxfwd_2:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*2]

dxfwd_3:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*3]

dxfwd_4:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*4]

dxfwd_5:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*5]

dxfwd_6:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*6]

dxfwd_7:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*7]

dxfwd_8:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*8]

dxfwd_9:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*9]

dxfwd_10:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*10]

dxfwd_11:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*11]

dxfwd_12:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*12]

dxfwd_13:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*13]

dxfwd_14:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*14]

dxfwd_15:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*15]

dxfwd_16:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*16]

dxfwd_17:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*17]

dxfwd_18:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*18]

dxfwd_19:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*19]

dxfwd_20:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*20]

dxfwd_21:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*21]

dxfwd_22:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*22]

dxfwd_23:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*23]

dxfwd_24:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*24]

dxfwd_25:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*25]

dxfwd_26:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*26]

dxfwd_27:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*27]

dxfwd_28:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*28]

dxfwd_29:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*29]

dxfwd_30:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*30]

dxfwd_31:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*31]

dxfwd_32:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*32]

dxfwd_33:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*33]

dxfwd_34:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*34]

dxfwd_35:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*35]

dxfwd_36:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*36]

dxfwd_37:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*37]

dxfwd_38:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*38]

dxfwd_39:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*39]

dxfwd_40:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*40]

dxfwd_41:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*41]

dxfwd_42:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*42]

dxfwd_43:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*43]

dxfwd_44:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*44]

dxfwd_45:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*45]

dxfwd_46:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*46]

dxfwd_47:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*47]

dxfwd_48:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*48]

dxfwd_49:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*49]

dxfwd_50:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*50]

dxfwd_51:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*51]

dxfwd_52:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*52]

dxfwd_53:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*53]

dxfwd_54:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*54]

dxfwd_55:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*55]

dxfwd_56:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*56]

dxfwd_57:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*57]

dxfwd_58:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*58]

dxfwd_59:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*59]

dxfwd_60:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*60]

dxfwd_61:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*61]

dxfwd_62:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*62]

dxfwd_63:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*63]

dxfwd_64:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*64]

dxfwd_65:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*65]

dxfwd_66:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*66]

dxfwd_67:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*67]

dxfwd_68:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*68]

dxfwd_69:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*69]

dxfwd_70:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*70]

dxfwd_71:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*71]

dxfwd_72:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*72]

dxfwd_73:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*73]

dxfwd_74:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*74]

dxfwd_75:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*75]

dxfwd_76:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*76]

dxfwd_77:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*77]

dxfwd_78:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*78]

dxfwd_79:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*79]

dxfwd_80:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*80]

dxfwd_81:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*81]

dxfwd_82:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*82]

dxfwd_83:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*83]

dxfwd_84:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*84]

dxfwd_85:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*85]

dxfwd_86:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*86]

dxfwd_87:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*87]

dxfwd_88:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*88]

dxfwd_89:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*89]

dxfwd_90:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*90]

dxfwd_91:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*91]

dxfwd_92:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*92]

dxfwd_93:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*93]

dxfwd_94:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*94]

dxfwd_95:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*95]

dxfwd_96:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*96]

dxfwd_97:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*97]

dxfwd_98:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*98]

dxfwd_99:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*99]

dxfwd_100:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*100]

dxfwd_101:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*101]

dxfwd_102:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*102]

dxfwd_103:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*103]

dxfwd_104:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*104]

dxfwd_105:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*105]

dxfwd_106:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*106]

dxfwd_107:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*107]

dxfwd_108:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*108]

dxfwd_109:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*109]

dxfwd_110:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*110]

dxfwd_111:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*111]

dxfwd_112:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*112]

dxfwd_113:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*113]

dxfwd_114:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*114]

dxfwd_115:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*115]

dxfwd_116:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*116]

dxfwd_117:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*117]

dxfwd_118:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*118]

dxfwd_119:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*119]

dxfwd_120:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*120]

dxfwd_121:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*121]

dxfwd_122:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*122]

dxfwd_123:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*123]

dxfwd_124:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*124]

dxfwd_125:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*125]

dxfwd_126:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*126]

dxfwd_127:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*127]

dxfwd_128:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*128]

dxfwd_129:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*129]

dxfwd_130:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*130]

dxfwd_131:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*131]

dxfwd_132:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*132]

dxfwd_133:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*133]

dxfwd_134:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*134]

dxfwd_135:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*135]

dxfwd_136:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*136]

dxfwd_137:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*137]

dxfwd_138:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*138]

dxfwd_139:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*139]

dxfwd_140:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*140]

dxfwd_141:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*141]

dxfwd_142:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*142]

dxfwd_143:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*143]

dxfwd_144:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*144]

dxfwd_145:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*145]

dxfwd_146:
    mov     rcx, QWORD PTR [rcx+8]
    mov     rax, QWORD PTR [rcx]
    jmp     QWORD PTR [rax+8*146]

_TEXT ENDS

_RDATA SEGMENT
ALIGN 8
PUBLIC  dxfwd_tab
dxfwd_tab LABEL PTR
    DQ      OFFSET dxfwd_0
    DQ      OFFSET dxfwd_1
    DQ      OFFSET dxfwd_2
    DQ      OFFSET dxfwd_3
    DQ      OFFSET dxfwd_4
    DQ      OFFSET dxfwd_5
    DQ      OFFSET dxfwd_6
    DQ      OFFSET dxfwd_7
    DQ      OFFSET dxfwd_8
    DQ      OFFSET dxfwd_9
    DQ      OFFSET dxfwd_10
    DQ      OFFSET dxfwd_11
    DQ      OFFSET dxfwd_12
    DQ      OFFSET dxfwd_13
    DQ      OFFSET dxfwd_14
    DQ      OFFSET dxfwd_15
    DQ      OFFSET dxfwd_16
    DQ      OFFSET dxfwd_17
    DQ      OFFSET dxfwd_18
    DQ      OFFSET dxfwd_19
    DQ      OFFSET dxfwd_20
    DQ      OFFSET dxfwd_21
    DQ      OFFSET dxfwd_22
    DQ      OFFSET dxfwd_23
    DQ      OFFSET dxfwd_24
    DQ      OFFSET dxfwd_25
    DQ      OFFSET dxfwd_26
    DQ      OFFSET dxfwd_27
    DQ      OFFSET dxfwd_28
    DQ      OFFSET dxfwd_29
    DQ      OFFSET dxfwd_30
    DQ      OFFSET dxfwd_31
    DQ      OFFSET dxfwd_32
    DQ      OFFSET dxfwd_33
    DQ      OFFSET dxfwd_34
    DQ      OFFSET dxfwd_35
    DQ      OFFSET dxfwd_36
    DQ      OFFSET dxfwd_37
    DQ      OFFSET dxfwd_38
    DQ      OFFSET dxfwd_39
    DQ      OFFSET dxfwd_40
    DQ      OFFSET dxfwd_41
    DQ      OFFSET dxfwd_42
    DQ      OFFSET dxfwd_43
    DQ      OFFSET dxfwd_44
    DQ      OFFSET dxfwd_45
    DQ      OFFSET dxfwd_46
    DQ      OFFSET dxfwd_47
    DQ      OFFSET dxfwd_48
    DQ      OFFSET dxfwd_49
    DQ      OFFSET dxfwd_50
    DQ      OFFSET dxfwd_51
    DQ      OFFSET dxfwd_52
    DQ      OFFSET dxfwd_53
    DQ      OFFSET dxfwd_54
    DQ      OFFSET dxfwd_55
    DQ      OFFSET dxfwd_56
    DQ      OFFSET dxfwd_57
    DQ      OFFSET dxfwd_58
    DQ      OFFSET dxfwd_59
    DQ      OFFSET dxfwd_60
    DQ      OFFSET dxfwd_61
    DQ      OFFSET dxfwd_62
    DQ      OFFSET dxfwd_63
    DQ      OFFSET dxfwd_64
    DQ      OFFSET dxfwd_65
    DQ      OFFSET dxfwd_66
    DQ      OFFSET dxfwd_67
    DQ      OFFSET dxfwd_68
    DQ      OFFSET dxfwd_69
    DQ      OFFSET dxfwd_70
    DQ      OFFSET dxfwd_71
    DQ      OFFSET dxfwd_72
    DQ      OFFSET dxfwd_73
    DQ      OFFSET dxfwd_74
    DQ      OFFSET dxfwd_75
    DQ      OFFSET dxfwd_76
    DQ      OFFSET dxfwd_77
    DQ      OFFSET dxfwd_78
    DQ      OFFSET dxfwd_79
    DQ      OFFSET dxfwd_80
    DQ      OFFSET dxfwd_81
    DQ      OFFSET dxfwd_82
    DQ      OFFSET dxfwd_83
    DQ      OFFSET dxfwd_84
    DQ      OFFSET dxfwd_85
    DQ      OFFSET dxfwd_86
    DQ      OFFSET dxfwd_87
    DQ      OFFSET dxfwd_88
    DQ      OFFSET dxfwd_89
    DQ      OFFSET dxfwd_90
    DQ      OFFSET dxfwd_91
    DQ      OFFSET dxfwd_92
    DQ      OFFSET dxfwd_93
    DQ      OFFSET dxfwd_94
    DQ      OFFSET dxfwd_95
    DQ      OFFSET dxfwd_96
    DQ      OFFSET dxfwd_97
    DQ      OFFSET dxfwd_98
    DQ      OFFSET dxfwd_99
    DQ      OFFSET dxfwd_100
    DQ      OFFSET dxfwd_101
    DQ      OFFSET dxfwd_102
    DQ      OFFSET dxfwd_103
    DQ      OFFSET dxfwd_104
    DQ      OFFSET dxfwd_105
    DQ      OFFSET dxfwd_106
    DQ      OFFSET dxfwd_107
    DQ      OFFSET dxfwd_108
    DQ      OFFSET dxfwd_109
    DQ      OFFSET dxfwd_110
    DQ      OFFSET dxfwd_111
    DQ      OFFSET dxfwd_112
    DQ      OFFSET dxfwd_113
    DQ      OFFSET dxfwd_114
    DQ      OFFSET dxfwd_115
    DQ      OFFSET dxfwd_116
    DQ      OFFSET dxfwd_117
    DQ      OFFSET dxfwd_118
    DQ      OFFSET dxfwd_119
    DQ      OFFSET dxfwd_120
    DQ      OFFSET dxfwd_121
    DQ      OFFSET dxfwd_122
    DQ      OFFSET dxfwd_123
    DQ      OFFSET dxfwd_124
    DQ      OFFSET dxfwd_125
    DQ      OFFSET dxfwd_126
    DQ      OFFSET dxfwd_127
    DQ      OFFSET dxfwd_128
    DQ      OFFSET dxfwd_129
    DQ      OFFSET dxfwd_130
    DQ      OFFSET dxfwd_131
    DQ      OFFSET dxfwd_132
    DQ      OFFSET dxfwd_133
    DQ      OFFSET dxfwd_134
    DQ      OFFSET dxfwd_135
    DQ      OFFSET dxfwd_136
    DQ      OFFSET dxfwd_137
    DQ      OFFSET dxfwd_138
    DQ      OFFSET dxfwd_139
    DQ      OFFSET dxfwd_140
    DQ      OFFSET dxfwd_141
    DQ      OFFSET dxfwd_142
    DQ      OFFSET dxfwd_143
    DQ      OFFSET dxfwd_144
    DQ      OFFSET dxfwd_145
    DQ      OFFSET dxfwd_146

_RDATA ENDS

END
