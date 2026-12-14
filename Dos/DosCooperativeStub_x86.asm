; DosCooperativeStub_x86.asm - The machine context capture and resume of the Dos
; cooperative layer, 32 bit build. See the cooperative section of DosEmulation.h.
;
; The pair has the shape the cooperative jump pair of the programs this layer serves
; has: the saved stack pointer is loaded, the saved instruction pointer goes on that
; stack for the ret to land on, the saved registers come back and the answer lands in
; eax, the register a setjmp call answers from. The segment saves such a pair carries
; are left out: a Windows user mode program cannot write the segment registers, and
; the port keeps the whole data group in one selector.
;
; The field offsets below are the offsets of the DosCooperativeRecord of DosEmulation.h.
; DosCooperative.cpp checks the header's offsets against these with static asserts.
.686P
.model flat, C

; The record's fields, in the header's order: Ebx, Ecx, Edx, Esi, Edi, Ebp, Esp, Eip.
RECORD_EBX EQU 0
RECORD_ECX EQU 4
RECORD_EDX EQU 8
RECORD_ESI EQU 12
RECORD_EDI EQU 16
RECORD_EBP EQU 20
RECORD_ESP EQU 24
RECORD_EIP EQU 28

; One argument (the record pointer) sits on the stack ahead of the return address, so the
; caller's stack pointer once the call is off the stack is the stack pointer at the entry
; of this routine plus the return address. The argument belongs to the caller, which pops
; it after the recording call site, exactly where the recorded stack pointer lands.
CALLER_STACK_ADJUST EQU 4

.CODE

; The three routines carry no exception handler, which is what the SAFESEH image the
; 32 bit link builds by default requires every routine of an image to declare. ml only
; writes the declaration out when it runs with /safeseh, which Dos.vcxproj passes to the
; 32 bit stub.
.SAFESEH DosCooperativeCaptureRecord
.SAFESEH DosCooperativeResumeRecord
.SAFESEH DosCooperativeReadStackPointer

; int DosCooperativeCaptureRecord(struct DosCooperativeRecord* pRecord)
;
; Records the point the call to this routine returns to: the address the return lands
; on, and the caller's stack pointer once the call is off the stack. The registers
; saved are the pair's set: the ones the resumed point must see as it had them, the
; volatile ones included, the way the original pair saved them.
;
; The recording path answers 0, in the register the call site answers from. The resume
; lands on the recorded point with the answer of the resume in the same register, so the
; call site answers the carried answer the way it answered 0 the first time, which is the
; shape the cooperative jump pair has.
DosCooperativeCaptureRecord PROC
    mov  eax, DWORD PTR [esp+4]              ; pRecord
    mov  DWORD PTR [eax+RECORD_EBX], ebx
    mov  DWORD PTR [eax+RECORD_ECX], ecx
    mov  DWORD PTR [eax+RECORD_EDX], edx
    mov  DWORD PTR [eax+RECORD_ESI], esi
    mov  DWORD PTR [eax+RECORD_EDI], edi
    mov  DWORD PTR [eax+RECORD_EBP], ebp
    lea  ecx, [esp+CALLER_STACK_ADJUST]
    mov  DWORD PTR [eax+RECORD_ESP], ecx
    mov  ecx, DWORD PTR [esp]
    mov  DWORD PTR [eax+RECORD_EIP], ecx
    xor  eax, eax                                ; the recording path answers 0
    ret
DosCooperativeCaptureRecord ENDP

; void DosCooperativeResumeRecord(const struct DosCooperativeRecord* pRecord, int iAnswer)
;
; Lands the recorded point back on its recorded stack pointer with its recorded
; registers, answering iAnswer, and never returns here. The frames the abandoned run
; left above the recorded point are dropped by the stack pointer write, which is what
; the original pair does with the stack pointer it saved.
DosCooperativeResumeRecord PROC
    mov  eax, DWORD PTR [esp+4]              ; pRecord
    mov  edx, DWORD PTR [esp+8]              ; iAnswer
    mov  esp, DWORD PTR [eax+RECORD_ESP]     ; onto the recorded stack
    push DWORD PTR [eax+RECORD_EIP]          ; the resume address, for the ret below
    push edx                                 ; the answer, for the pop below
    mov  ebx, DWORD PTR [eax+RECORD_EBX]
    mov  ecx, DWORD PTR [eax+RECORD_ECX]
    mov  edx, DWORD PTR [eax+RECORD_EDX]
    mov  esi, DWORD PTR [eax+RECORD_ESI]
    mov  edi, DWORD PTR [eax+RECORD_EDI]
    mov  ebp, DWORD PTR [eax+RECORD_EBP]
    pop  eax                                 ; the answer, in the register setjmp answers from
    ret                                      ; lands on the recorded point, at the recorded depth
DosCooperativeResumeRecord ENDP

; void DosCooperativeReadStackPointer(void** ppStackPointer)
;
; Reports the stack pointer the call runs on, so a caller can record which stack a run
; is on. The cooperative contexts of a cooperative run are the stacks of the run, and
; the pair that switches a run onto its own stack names the stack by its top.
DosCooperativeReadStackPointer PROC
    mov  eax, DWORD PTR [esp+4]              ; ppStackPointer
    mov  DWORD PTR [eax], esp
    ret
DosCooperativeReadStackPointer ENDP

END
