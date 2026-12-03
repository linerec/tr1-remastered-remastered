; Export stubs: tail-jump to the real functions in tomb1_orig.dll. The target pointers
; (g_fwd_*) are filled in by DllMain after the original DLL is loaded. A plain jmp keeps
; registers and stack untouched, so the exports' signatures don't need to be known.
EXTERN g_fwd_run:QWORD
EXTERN g_fwd_patch:QWORD

.code

run PROC
    jmp QWORD PTR [g_fwd_run]
run ENDP

patchSaveIfNeeded PROC
    jmp QWORD PTR [g_fwd_patch]
patchSaveIfNeeded ENDP

END
