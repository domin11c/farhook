.syntax unified
.text
.arm
.balign 4
.global arm_simple
.type arm_simple,%function
arm_simple:
    push {r4, lr}
    add r0, r0, #1
    add r0, r0, #2
    pop {r4, pc}

.global arm_literal
.type arm_literal,%function
arm_literal:
    ldr r1, 1f
    add r0, r0, r1
    bx lr
1:  .word 3

.global arm_adr
.type arm_adr,%function
arm_adr:
    adr r1, 1f
    ldr r1, [r1]
    add r0, r0, r1
    bx lr
1:  .word 3

.global arm_literal_negative
.type arm_literal_negative,%function
    .word 3
arm_literal_negative:
    ldr r1, [pc, #-12]
    add r0, r0, r1
    bx lr

.global arm_adr_negative
.type arm_adr_negative,%function
    .word 3
arm_adr_negative:
    sub r1, pc, #12
    ldr r1, [r1]
    add r0, r0, r1
    bx lr

.global arm_bad_pc
.type arm_bad_pc,%function
arm_bad_pc:
    mov r0, pc
    nop
    bx lr

.global arm_bad_literal
.type arm_bad_literal,%function
arm_bad_literal:
    ldr r0, [pc, #-4]
    nop
    bx lr

.global arm_branch
.type arm_branch,%function
arm_branch:
    b 1f
    add r0, r0, #99
1:  add r0, r0, #3
    bx lr

.global arm_internal
.type arm_internal,%function
arm_internal:
    b 1f
1:  add r0, r0, #3
    bx lr

.global arm_cond
.type arm_cond,%function
arm_cond:
    cmp r0, #0
    beq 1f
    add r0, r0, #3
    bx lr
1:  mov r0, #77
    bx lr

.global arm_call
.type arm_call,%function
arm_call:
    push {r4, lr}
    bl arm_helper
    add r0, r0, #1
    pop {r4, pc}
arm_helper:
    add r0, r0, #2
    bx lr

.global arm_exchange
.type arm_exchange,%function
arm_exchange:
    push {r4, lr}
    blx thumb_helper
    add r0, r0, #1
    pop {r4, pc}

.global hook_arm
.type hook_arm,%function
hook_arm:
    push {r4, lr}
    ldr r12, =original_slot
    ldr r12, [r12]
    blx r12
    add r0, r0, #100
    pop {r4, pc}

.thumb
.balign 4
.global thumb_simple
.thumb_func
thumb_simple:
    push {r4, lr}
    adds r0, #1
    adds r0, #1
    adds r0, #1
    nop
    pop {r4, pc}

.balign 4
    nop
.global thumb_halfword
.thumb_func
thumb_halfword:
    push {r4, lr}
    adds r0, #1
    adds r0, #1
    adds r0, #1
    nop
    nop
    pop {r4, pc}

.balign 4
.global thumb_wide
.thumb_func
thumb_wide:
    push.w {r4, r5, r6, r7, r8, lr}
    add.w r0, r0, #1
    add.w r0, r0, #2
    pop.w {r4, r5, r6, r7, r8, pc}

.balign 4
.global thumb_split
.thumb_func
thumb_split:
    push {r4, lr}
    nop
    adds r0, #1
    add.w r0, r0, #2
    pop {r4, pc}

.balign 4
    nop
.global thumb_halfword_split
.thumb_func
thumb_halfword_split:
    push {r4, lr}
    nop
    add.w r0, r0, #1
    add.w r0, r0, #2
    pop {r4, pc}

.balign 4
.global thumb_literal
.thumb_func
thumb_literal:
    ldr r1, 1f
    adds r0, r0, r1
    nop
    nop
    bx lr
    .balign 4
1:  .word 3

.balign 4
    nop
.global thumb_literal_halfword
.thumb_func
thumb_literal_halfword:
    ldr r1, 1f
    adds r0, r0, r1
    nop
    nop
    nop
    bx lr
    .balign 4
1:  .word 3

.balign 4
.global thumb_literal_wide
.thumb_func
thumb_literal_wide:
    ldr.w r1, 1f
    add.w r0, r0, r1
    bx lr
    .balign 4
1:  .word 3

.balign 4
    .word 3
.global thumb_literal_negative
.thumb_func
thumb_literal_negative:
    ldr.w r1, [pc, #-8]
    add.w r0, r0, r1
    bx lr

.balign 4
    .word 3
.global thumb_adr_negative
.thumb_func
thumb_adr_negative:
    subw r1, pc, #8
    ldr r1, [r1]
    adds r0, r0, r1
    bx lr

.balign 4
.global thumb_adr
.thumb_func
thumb_adr:
    adr r1, 1f
    ldr r1, [r1]
    adds r0, r0, r1
    nop
    bx lr
    .balign 4
1:  .word 3

.balign 4
.global thumb_adr_wide
.thumb_func
thumb_adr_wide:
    adr.w r1, 1f
    ldr r1, [r1]
    adds r0, r0, r1
    bx lr
    .balign 4
1:  .word 3

.balign 4
.global thumb_branch
.thumb_func
thumb_branch:
    b 1f
    adds r0, #99
    nop
    nop
1:  adds r0, #3
    bx lr

.balign 4
.global thumb_internal
.thumb_func
thumb_internal:
    b 1f
    adds r0, #99
1:  adds r0, #1
    adds r0, #2
    bx lr

.balign 4
.global thumb_cond
.thumb_func
thumb_cond:
    cmp r0, #0
    beq 1f
    adds r0, #3
    nop
    bx lr
1:  movs r0, #77
    bx lr

.balign 4
.global thumb_cond_wide
.thumb_func
thumb_cond_wide:
    cmp r0, #0
    beq.w 1f
    adds r0, #3
    bx lr
1:  movs r0, #77
    bx lr

.balign 4
.global thumb_branch_wide
.thumb_func
thumb_branch_wide:
    b.w 1f
    nop
    nop
1:  adds r0, #3
    bx lr

.balign 4
.global thumb_call
.thumb_func
thumb_call:
    push {r4, lr}
    bl thumb_helper
    adds r0, #1
    pop {r4, pc}

.thumb_func
thumb_helper:
    adds r0, #2
    bx lr

.balign 4
    nop
.global thumb_exchange
.thumb_func
thumb_exchange:
    push {r4, lr}
    blx arm_helper
    adds r0, #1
    nop
    pop {r4, pc}

.balign 4
.global thumb_it
.thumb_func
thumb_it:
    cmp r0, #0
    it eq
    moveq r0, #3
    nop
    bx lr

.balign 4
.global thumb_cbz
.thumb_func
thumb_cbz:
    cbz r0, 1f
    adds r0, #3
    nop
    nop
1:  bx lr

.balign 4
.global thumb_bad_pc
.thumb_func
thumb_bad_pc:
    mov r0, pc
    nop
    nop
    nop
    bx lr

.balign 4
.global thumb_bad_literal
.thumb_func
thumb_bad_literal:
    ldr r0, [pc, #0]
    nop
    nop
    nop
    bx lr

.balign 4
.global thumb_bad_branch
.thumb_func
thumb_bad_branch:
    .hword 0xe001 // B to second halfword of the ADD.W below
    nop
    add.w r0, r0, #3
    bx lr

.balign 4
.global thumb_bad_table
.thumb_func
thumb_bad_table:
    tbb [pc, r0]
    nop
    nop
    bx lr

.balign 4
.global hook_thumb
.thumb_func
hook_thumb:
    push {r4, lr}
    ldr r3, =original_slot
    ldr r3, [r3]
    blx r3
    add.w r0, r0, #100
    pop {r4, pc}
