; DosCooperativeStub_x64.asm - The machine context capture and resume of the Dos
; cooperative layer, 64 bit build. See the cooperative section of DosEmulation.h.
;
; The pair has the same shape as the 32 bit stub of the same names, in the Microsoft x64
; calling convention: the record pointer comes in through rcx and the answer through
; edx, and the resume restores the non-volatile registers the convention hands across a
; call together with the volatile pair the cooperative jump pair of the programs this
; layer serves saved. The record pointer is parked in rbx, which the resume restores
; last, so the record stays addressable through the stack pointer write.
;
; The field offsets below are the offsets of the DosCooperativeRecord of DosEmulation.h.
; DosCooperative.cpp checks the header's offsets against these with static asserts.

RECORD_RBX EQU 0
RECORD_RCX EQU 8
RECORD_RDX EQU 16
RECORD_RSI EQU 24
RECORD_RDI EQU 32
RECORD_RBP EQU 40
RECORD_RSP EQU 48
RECORD_RIP EQU 56
RECORD_R12 EQU 64
RECORD_R13 EQU 72
RECORD_R14 EQU 80
RECORD_R15 EQU 88

; The x64 call pushes only the return address - the arguments go into the shadow space -
; so the caller's stack pointer after the call is the stack pointer at the entry of
; this routine plus the return address.
CALLER_STACK_ADJUST EQU 8

.CODE

; int DosCooperativeCaptureRecord(struct DosCooperativeRecord* pRecord)
;
; Records the point the call to this routine returns to, the way the 32 bit stub does,
; and answers 0 on the recording path, the way the 32 bit stub does: the resume lands on
; the recorded point with the answer of the resume in rax, so the recording call site
; answers the carried answer the way it answered 0 the first time.
; The rcx save writes rcx's own value to the memory rcx points at, which needs rcx
; intact as the base and leaves it saved at the same time.
DosCooperativeCaptureRecord PROC
    mov  QWORD PTR [rcx+RECORD_RBX], rbx
    mov  QWORD PTR [rcx+RECORD_RDX], rdx
    mov  QWORD PTR [rcx+RECORD_RSI], rsi
    mov  QWORD PTR [rcx+RECORD_RDI], rdi
    mov  QWORD PTR [rcx+RECORD_RBP], rbp
    mov  QWORD PTR [rcx+RECORD_R12], r12
    mov  QWORD PTR [rcx+RECORD_R13], r13
    mov  QWORD PTR [rcx+RECORD_R14], r14
    mov  QWORD PTR [rcx+RECORD_R15], r15
    lea  rax, [rsp+CALLER_STACK_ADJUST]
    mov  QWORD PTR [rcx+RECORD_RSP], rax
    mov  rax, QWORD PTR [rsp]
    mov  QWORD PTR [rcx+RECORD_RIP], rax
    mov  QWORD PTR [rcx+RECORD_RCX], rcx
    xor  eax, eax                                ; the recording path answers 0
    ret
DosCooperativeCaptureRecord ENDP

; void DosCooperativeResumeRecord(const struct DosCooperativeRecord* pRecord, int iAnswer)
;
; Lands the recorded point back on its recorded stack pointer with its recorded
; registers, answering iAnswer, and never returns here. r10 carries the resume address
; and rax the answer, neither of them touched by the register restores, and rcx and rbx
; are restored last: each is the base of its own read, so the read lands before the
; write.
;
; The recorded stack pointer is the caller's stack pointer after its call, which the
; convention aligns the way a call entry wants it, so the jump needs no alignment fix.
DosCooperativeResumeRecord PROC
    mov  rbx, rcx                            ; the record pointer, parked off the abandoned stack
    mov  rax, rdx                            ; the answer, in the register setjmp answers from
    mov  rsp, QWORD PTR [rbx+RECORD_RSP]     ; onto the recorded stack
    mov  r10, QWORD PTR [rbx+RECORD_RIP]     ; the resume address
    mov  rsi, QWORD PTR [rbx+RECORD_RSI]
    mov  rdi, QWORD PTR [rbx+RECORD_RDI]
    mov  rbp, QWORD PTR [rbx+RECORD_RBP]
    mov  r12, QWORD PTR [rbx+RECORD_R12]
    mov  r13, QWORD PTR [rbx+RECORD_R13]
    mov  r14, QWORD PTR [rbx+RECORD_R14]
    mov  r15, QWORD PTR [rbx+RECORD_R15]
    mov  rdx, QWORD PTR [rbx+RECORD_RDX]
    mov  rcx, QWORD PTR [rbx+RECORD_RCX]
    mov  rbx, QWORD PTR [rbx+RECORD_RBX]
    jmp  r10
DosCooperativeResumeRecord ENDP

; void DosCooperativeReadStackPointer(void** ppStackPointer)
;
; Reports the stack pointer the call runs on, the way the 32 bit stub does.
DosCooperativeReadStackPointer PROC
    mov  QWORD PTR [rcx], rsp
    ret
DosCooperativeReadStackPointer ENDP

END
