; WatcomJumpStub_x86.asm - The record call of the Watcom cooperative jump pair, 32 bit
; build. See the cooperative jump section of WatcomEmulation.h.
;
; The record call is a leaf, for the reasons in the header of the 64 bit stub of the same
; name, and it has the shape the record call of the original's SETJMP.ASM has: the
; registers are saved, the caller's return address and the caller's stack pointer once the
; call is off the stack are recorded, and the routine answers 0 from its own ret. A resume
; of the record lands on that point with the answer of the jump in eax, and runs nothing
; of this routine.
;
; The field offsets below are the offsets of the DosCooperativeRecord of DosEmulation.h,
; and of the owner context slot of the sWatcomJumpRecord of WatcomEmulation.h.
; WatcomCooperative.cpp checks both against these with static asserts.

; The record's fields, in the header's order: Ebx, Ecx, Edx, Esi, Edi, Ebp, Esp, Eip.
RECORD_EBX EQU 0
RECORD_ECX EQU 4
RECORD_EDX EQU 8
RECORD_ESI EQU 12
RECORD_EDI EQU 16
RECORD_EBP EQU 20
RECORD_ESP EQU 24
RECORD_EIP EQU 28

; The owner context slot sits behind the machine context of the record.
WATCOM_RECORD_OWNER EQU 32

; One argument (the record pointer) sits on the stack ahead of the return address, so the
; caller's stack pointer once the call is off the stack is the stack pointer at the entry
; of this routine plus the return address. The argument belongs to the caller, which pops
; it after the recording call site, exactly where the recorded stack pointer lands.
CALLER_STACK_ADJUST EQU 4

.686P
.model flat, C

; The Dos entry that answers the cooperative context the calling context runs on. The
; model's C language type decorates the reference with the leading underscore MSVC's C
; functions carry.
EXTRN DosCooperativeCurrentContext:PROC

.CODE

; int setjmp_(struct sWatcomJumpRecord* pRecord)
;
; Records the point the call to this routine returns to, the way the 64 bit stub of the
; same name does, and answers 0 on the recording path. The registers saved are the Dos
; layer's resume set, and the record pointer rides in esi across the context call, so the
; record stays addressable while the call runs. esi is caller saved, so the recording call
; site never reads the value back, and it comes back from the record's own esi slot after
; the call.
setjmp_ PROC
    mov  eax, DWORD PTR [esp+4]              ; pRecord
    mov  esi, eax                                ; the record pointer, across the call below
    mov  DWORD PTR [eax+RECORD_EBX], ebx
    mov  DWORD PTR [eax+RECORD_ECX], ecx
    mov  DWORD PTR [eax+RECORD_EDX], edx
    mov  DWORD PTR [eax+RECORD_ESI], esi
    mov  DWORD PTR [eax+RECORD_EDI], edi
    mov  DWORD PTR [eax+RECORD_EBP], ebp

    call DosCooperativeCurrentContext
    mov  DWORD PTR [esi+WATCOM_RECORD_OWNER], eax
    mov  esi, DWORD PTR [esi+RECORD_ESI]

    ; The recorded point: the caller's return address and the caller's stack pointer once
    ; the call is off the stack. The record pointer is esi here - the call answered its
    ; context in eax, which is the register the recording call site answers from.
    lea  ecx, [esp+CALLER_STACK_ADJUST]
    mov  DWORD PTR [esi+RECORD_ESP], ecx
    mov  ecx, DWORD PTR [esp]
    mov  DWORD PTR [esi+RECORD_EIP], ecx

    xor  eax, eax                                ; the recording path answers 0
    ret
setjmp_ ENDP

END
