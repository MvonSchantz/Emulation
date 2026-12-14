; WatcomJumpStub_x64.asm - The record call of the Watcom cooperative jump pair, 64 bit
; build. See the cooperative jump section of WatcomEmulation.h.
;
; The record call is a leaf: it writes its record and answers from its own ret, with no
; frame of its own between the record and the recording call site. The leaf shape is what
; makes the pair land. A resume of the record lands on the recorded point, which this
; routine records as the point its own caller returns to, and answers the value the jump
; carried there. Nothing of the record call runs on that path - not its prologue, not its
; epilogue - so no frame below the recorded point is popped, which is how the original's
; leaf record call of SETJMP.ASM behaves.
;
; A record call written in C cannot record that point: the C compiler puts the record
; call's own frame above the recording call site, so the record lands inside the record
; call, and a resume runs the record call's epilogue, which pops return addresses from
; the region below the recorded stack pointer that the parked deeper run has reused.
;
; The field offsets below are the offsets of the DosCooperativeRecord of DosEmulation.h,
; and of the owner context slot of the sWatcomJumpRecord of WatcomEmulation.h.
; WatcomCooperative.cpp checks both against these with static asserts.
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

; The owner context slot sits behind the machine context of the record.
WATCOM_RECORD_OWNER EQU 96

; The x64 call pushes only the return address - the arguments go into the shadow space -
; so the caller's stack pointer after the call is the stack pointer at the entry of this
; routine plus the return address.
CALLER_STACK_ADJUST EQU 8

; The shadow space the Microsoft x64 convention wants a call to have reserved.
CALL_SHADOW_SPACE EQU 32

; The Dos entry that answers the cooperative context the calling context runs on. The x64
; build of the compiler leaves C function names undecorated, which is the name the
; reference below wants.
EXTRN DosCooperativeCurrentContext:PROC

; The registers the Dos layer's resume restores, the ones the cooperative pair saved.
; The record pointer is saved into the rcx slot, the way the Dos capture saves its own,
; and rcx is caller saved, so the recording call site never reads the slot back.
.CODE

; int setjmp_(struct sWatcomJumpRecord* pRecord)
;
; Records the point the call to this routine returns to - the caller's return address and
; the caller's stack pointer once the call is off the stack - with the registers the
; Dos layer's resume restores, and the cooperative context this call runs on, which is
; the context a resume of the record lands back on.
;
; The recording path answers 0, in the register the call site answers from. The resume
; lands on the recorded point with the answer of the jump in the same register, so the
; call site answers the carried answer the way it answered 0 the first time, with nothing
; of this routine run on that path.
;
; The stack pointer write and the answer are done last, so the context call below leaves
; the record pointer addressable and the alignment intact.
setjmp_ PROC
    mov  QWORD PTR [rcx+RECORD_RBX], rbx
    mov  QWORD PTR [rcx+RECORD_RDX], rdx
    mov  QWORD PTR [rcx+RECORD_RSI], rsi
    mov  QWORD PTR [rcx+RECORD_RDI], rdi
    mov  QWORD PTR [rcx+RECORD_RBP], rbp
    mov  QWORD PTR [rcx+RECORD_R12], r12
    mov  QWORD PTR [rcx+RECORD_R13], r13
    mov  QWORD PTR [rcx+RECORD_R14], r14
    mov  QWORD PTR [rcx+RECORD_R15], r15
    mov  QWORD PTR [rcx+RECORD_RCX], rcx

    ; The cooperative context this call runs on. The record pointer rides on the stack
    ; across the call, which is what keeps the stack 16 bit aligned at the call.
    push rcx
    sub  rsp, CALL_SHADOW_SPACE
    call DosCooperativeCurrentContext
    add  rsp, CALL_SHADOW_SPACE
    pop  rcx
    mov  QWORD PTR [rcx+WATCOM_RECORD_OWNER], rax

    ; The recorded point: the caller's return address and the caller's stack pointer once
    ; the call is off the stack.
    lea  rax, [rsp+CALLER_STACK_ADJUST]
    mov  QWORD PTR [rcx+RECORD_RSP], rax
    mov  rax, QWORD PTR [rsp]
    mov  QWORD PTR [rcx+RECORD_RIP], rax

    xor  eax, eax                                ; the recording path answers 0
    ret
setjmp_ ENDP

END
