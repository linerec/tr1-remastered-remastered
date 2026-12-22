; Export stubs: tail-jump to the real functions in tomb1_orig.dll. The target pointers
; (g_fwd_*) are filled in by DllMain after the original DLL is loaded. A plain jmp keeps
; registers and stack untouched, so the exports' signatures don't need to be known.
EXTERN g_fwd_run:QWORD
EXTERN trr_prepare_home:PROC
EXTERN g_fwd_patch:QWORD

.code

run PROC FRAME
    ; Execute outside the loader lock, before the engine opens its data.
    ; Preserve all four Windows x64 argument registers and shadow space.
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h],rcx
    mov [rsp+28h],rdx
    mov [rsp+30h],r8
    mov [rsp+38h],r9
    movaps [rsp+40h],xmm0
    movaps [rsp+50h],xmm1
    movaps [rsp+60h],xmm2
    movaps [rsp+70h],xmm3
    call trr_prepare_home
    movaps xmm3,[rsp+70h]
    movaps xmm2,[rsp+60h]
    movaps xmm1,[rsp+50h]
    movaps xmm0,[rsp+40h]
    mov r9,[rsp+38h]
    mov r8,[rsp+30h]
    mov rdx,[rsp+28h]
    mov rcx,[rsp+20h]
    add rsp,88h
    jmp QWORD PTR [g_fwd_run]
run ENDP

patchSaveIfNeeded PROC
    jmp QWORD PTR [g_fwd_patch]
patchSaveIfNeeded ENDP

END
