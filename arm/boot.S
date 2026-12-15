.section .boot,"ax"
.global _start
_start:
    msr daifset, #15
    ldr x0, =__stack
    mov sp, x0
    ldr x0, =__bss
    ldr x1, =__end
1:  stp xzr, xzr, [x0], #16
    cmp x0, x1
    b.lo 1b
    adr x0, vectors
    msr vbar_el1, x0
    isb
    bl boot
    b .

// PSCI passes the logical index in x0. Never clear shared BSS again.
.global secondary_entry
secondary_entry:
    msr daifset, #15
    ldr x1, =__stack
    add x1, x1, x0, lsl #16
    mov sp, x1
    adr x0, vectors
    msr vbar_el1, x0
    isb
    bl secondary
    b .

// Only EL0 runs with IRQs enabled. Each EL1 stack never nests.
.balign 2048
vectors:
.rept 8
    b fatal
    .balign 128
.endr
    b sync
    .balign 128
    b irq
    .balign 128
.rept 6
    b fatal
    .balign 128
.endr

// Preserve the scheduler's ABI context across eret and the following trap.
// The saved frame pointer stays on the privileged stack throughout EL0.
.global enter
enter:
    stp x29,x30,[sp,#-16]!
    stp x27,x28,[sp,#-16]!
    stp x25,x26,[sp,#-16]!
    stp x23,x24,[sp,#-16]!
    stp x21,x22,[sp,#-16]!
    stp x19,x20,[sp,#-16]!
    stp x0,xzr,[sp,#-16]!
    // EL1 uses general registers only. Preserve the EL0 vector bank, FP
    // control and thread pointer so migration cannot leak a peer's state.
    ldp x1,x2,[x0,#272]
    msr fpcr,x1
    msr fpsr,x2
    ldr x1,[x0,#288]
    msr tpidr_el0,x1
    ldp q0,q1,[x0,#304]
    ldp q2,q3,[x0,#336]
    ldp q4,q5,[x0,#368]
    ldp q6,q7,[x0,#400]
    ldp q8,q9,[x0,#432]
    ldp q10,q11,[x0,#464]
    ldp q12,q13,[x0,#496]
    ldp q14,q15,[x0,#528]
    ldp q16,q17,[x0,#560]
    ldp q18,q19,[x0,#592]
    ldp q20,q21,[x0,#624]
    ldp q22,q23,[x0,#656]
    ldp q24,q25,[x0,#688]
    ldp q26,q27,[x0,#720]
    ldp q28,q29,[x0,#752]
    ldp q30,q31,[x0,#784]
    ldr x1,[x0,#248]
    msr sp_el0,x1
    ldp x1,x2,[x0,#256]
    msr elr_el1,x1
    msr spsr_el1,x2
    ldp x1,x2,[x0,#8]
    ldp x3,x4,[x0,#24]
    ldp x5,x6,[x0,#40]
    ldp x7,x8,[x0,#56]
    ldp x9,x10,[x0,#72]
    ldp x11,x12,[x0,#88]
    ldp x13,x14,[x0,#104]
    ldp x15,x16,[x0,#120]
    ldp x17,x18,[x0,#136]
    ldp x19,x20,[x0,#152]
    ldp x21,x22,[x0,#168]
    ldp x23,x24,[x0,#184]
    ldp x25,x26,[x0,#200]
    ldp x27,x28,[x0,#216]
    ldp x29,x30,[x0,#232]
    ldr x0,[x0]
    eret

sync:
    stp x0,x1,[sp,#-16]!
    mov x0,#0
    b save
irq:
    stp x0,x1,[sp,#-16]!
    mov x0,#1
save:
    ldr x1,[sp,#16]
    stp x2,x3,[x1,#16]
    stp x4,x5,[x1,#32]
    stp x6,x7,[x1,#48]
    stp x8,x9,[x1,#64]
    stp x10,x11,[x1,#80]
    stp x12,x13,[x1,#96]
    stp x14,x15,[x1,#112]
    stp x16,x17,[x1,#128]
    stp x18,x19,[x1,#144]
    stp x20,x21,[x1,#160]
    stp x22,x23,[x1,#176]
    stp x24,x25,[x1,#192]
    stp x26,x27,[x1,#208]
    stp x28,x29,[x1,#224]
    mrs x2,sp_el0
    stp x30,x2,[x1,#240]
    mrs x2,elr_el1
    mrs x3,spsr_el1
    stp x2,x3,[x1,#256]
    mrs x2,fpcr
    mrs x3,fpsr
    stp x2,x3,[x1,#272]
    mrs x2,tpidr_el0
    str x2,[x1,#288]
    stp q0,q1,[x1,#304]
    stp q2,q3,[x1,#336]
    stp q4,q5,[x1,#368]
    stp q6,q7,[x1,#400]
    stp q8,q9,[x1,#432]
    stp q10,q11,[x1,#464]
    stp q12,q13,[x1,#496]
    stp q14,q15,[x1,#528]
    stp q16,q17,[x1,#560]
    stp q18,q19,[x1,#592]
    stp q20,q21,[x1,#624]
    stp q22,q23,[x1,#656]
    stp q24,q25,[x1,#688]
    stp q26,q27,[x1,#720]
    stp q28,q29,[x1,#752]
    stp q30,q31,[x1,#784]
    ldp x2,x3,[sp],#16
    stp x2,x3,[x1]
    add sp,sp,#16
    ldp x19,x20,[sp],#16
    ldp x21,x22,[sp],#16
    ldp x23,x24,[sp],#16
    ldp x25,x26,[sp],#16
    ldp x27,x28,[sp],#16
    ldp x29,x30,[sp],#16
    ret

.section .rodata
.global atlas
atlas:
    .incbin "arm/font.raw"

.balign 4
.global relief
relief:
    .incbin "arm/relief.raw"
