
.intel_syntax noprefix
.text
.equ BLOCK, 0x749600
.equ CLOCK, 0x1785000
.equ DEBT, 0
.equ CADENCE, 8
.equ INPUT_PHASE, 16
.equ WALL, 24
.equ SIMULATED, 32
.equ ABANDONED, 40
.equ CONTEXT, 48
.equ INPUT_TICKS, 52
.equ MENU_STEP, 56
.equ RESETS, 60

.globl _frame_time
_frame_time:
    .long commit_frame - _frame_time
    .long timed_repeat - _frame_time
    .long menu_timeout - _frame_time
    .long drop_gravity - _frame_time
    .long drop_position - _frame_time

.macro game_offset pc, address
    .long \address - (BLOCK + \pc - _frame_time)
.endm
.macro relative_jump address
    .byte 0xe9
    .long \address - (BLOCK + (. - _frame_time) + 4)
.endm

# This runs once, only after the original pacing decision accepts the frame.
# The game gets simulation time, while input and the menu count wall time.
commit_frame:
    push eax
    push ecx
    push edx
    sub esp, 8
    fstp qword ptr [esp]
    movsd xmm0, [esp]
    pxor xmm5, xmm5
    maxsd xmm0, xmm5
    call frame_pc
frame_pc:
    pop eax
    .byte 0x8d, 0x88
    game_offset frame_pc, CLOCK
    .byte 0x8b, 0x90
    game_offset frame_pc, 0xc06f3c
    movsd [ecx + WALL], xmm0

    # Room and main routine determine the life of a simulation debt.
    # Movies, the inventory and suspension must not carry debt into play.
    movzx eax, word ptr [edx + 0x4fac]
    shl eax, 8
    mov al, [edx + 0x20]
    test dword ptr [edx + 0x501c], 0x14040000
    jz check_suspension
    or eax, 0x01000000
check_suspension:
    test dword ptr [edx + 0x5020], 0x10000000
    jz check_stop
    or eax, 0x02000000
check_stop:
    test dword ptr [edx + 0x170], 0x10000000
    jz check_context
    or eax, 0x04000000
check_context:
    inc eax
    cmp eax, [ecx + CONTEXT]
    jne reset_clock
    call gap_pc
gap_pc:
    pop edx
    .byte 0x66, 0x0f, 0x2e, 0x82
    .long long_gap - gap_pc
    jbe keep_clock
reset_clock:
    mov [ecx + CONTEXT], eax
    inc dword ptr [ecx + RESETS]
    movsd xmm2, [ecx + DEBT]
    addsd xmm2, [ecx + ABANDONED]
    movsd [ecx + DEBT], xmm5
    movsd [ecx + INPUT_PHASE], xmm5
    call reset_pc
reset_pc:
    pop edx
    .byte 0xf2, 0x0f, 0x10, 0x8a
    .long step_60 - reset_pc
    movsd [ecx + CADENCE], xmm1
    .byte 0xf2, 0x0f, 0x5d, 0x82
    .long step_30 - reset_pc
    movsd xmm3, [ecx + WALL]
    subsd xmm3, xmm0
    addsd xmm2, xmm3
    movsd [ecx + ABANDONED], xmm2
keep_clock:
    call constants
constants:
    pop edx
    # XMM0 is this context's accepted wall step. UI never consumes debt.
    movapd xmm1, xmm0
    .byte 0xf2, 0x0f, 0x59, 0x8a
    .long hz_30 - constants
    cvtsd2ss xmm2, xmm1
    movss [ecx + MENU_STEP], xmm2
    movapd xmm1, xmm0
    .byte 0xf2, 0x0f, 0x5d, 0x8a
    .long input_max - constants
    .byte 0xf2, 0x0f, 0x59, 0x8a
    .long hz_30 - constants
    .byte 0x83, 0xba
    game_offset constants, 0xc2b7a0
    .byte 30
    je input_rate_ready
    addsd xmm1, xmm1
input_rate_ready:
    addsd xmm1, [ecx + INPUT_PHASE]
    cvttsd2si eax, xmm1
    mov [ecx + INPUT_TICKS], eax
    cvtsi2sd xmm2, eax
    subsd xmm1, xmm2
    movsd [ecx + INPUT_PHASE], xmm1

    # Allow a larger step after sustained slow frames. A single hitch uses
    # the previous cadence and leaves the difference in the accumulator.
    movsd xmm1, [ecx + CADENCE]
    movapd xmm2, xmm0
    .byte 0xf2, 0x0f, 0x5d, 0x92
    .long step_max - constants
    subsd xmm2, xmm1
    .byte 0xf2, 0x0f, 0x59, 0x92
    .long adaptation - constants
    addsd xmm2, xmm1
    movsd [ecx + CADENCE], xmm2
    addsd xmm1, xmm1
    .byte 0xf2, 0x0f, 0x5f, 0x8a
    .long step_30 - constants
    .byte 0xf2, 0x0f, 0x5d, 0x8a
    .long step_max - constants

    # Process this frame first, then repay at most 25% of the normal step
    # within the stable range. Never emit more time than has elapsed.
    movapd xmm2, xmm0
    minsd xmm2, xmm1
    movapd xmm3, xmm1
    subsd xmm3, xmm2
    movapd xmm4, xmm2
    .byte 0xf2, 0x0f, 0x59, 0xa2
    .long recovery - constants
    minsd xmm3, xmm4
    minsd xmm3, [ecx + DEBT]
    addsd xmm2, xmm3
    movsd [ecx + SIMULATED], xmm2
    movsd xmm4, [ecx + DEBT]
    addsd xmm4, xmm0
    subsd xmm4, xmm2
    maxsd xmm4, xmm5
    movapd xmm3, xmm4
    .byte 0xf2, 0x0f, 0x5d, 0xa2
    .long long_gap - constants
    movsd [ecx + DEBT], xmm4
    subsd xmm3, xmm4
    addsd xmm3, [ecx + ABANDONED]
    movsd [ecx + ABANDONED], xmm3
    movsd [esp], xmm2
    fld qword ptr [esp]
    add esp, 8
    pop edx
    pop ecx
    pop eax
    relative_jump 0x654ad5

timed_repeat:
    push ecx
    call repeat_pc
repeat_pc:
    pop ecx
    .byte 0x8b, 0x81
    game_offset repeat_pc, CLOCK + INPUT_TICKS
    .byte 0x0f, 0xbe, 0x89
    game_offset repeat_pc, 0xc5a670
    imul eax, ecx
    pop ecx
    ret

# The video settings confirmation countdown previously used the simulation
# step and could skip below zero. It now expires on the UI's own clock.
menu_timeout:
    pushfd
    push eax
    call timeout_pc
timeout_pc:
    pop eax
    .byte 0xd8, 0xa0
    game_offset timeout_pc, CLOCK + MENU_STEP
    fstp dword ptr [esi + 0x178]
    mov eax, [esi + 0x178]
    test eax, eax
    jns timeout_ready
    mov dword ptr [esi + 0x178], 0
timeout_ready:
    pop eax
    popfd
    ret


# Preserve the original 30 Hz trajectory for a native step of one.
# Split steps analytically so falling position is independent of partition.
drop_gravity:
    push eax
    call gravity_pc
gravity_pc:
    pop eax
    .byte 0x8b, 0x80
    game_offset gravity_pc, 0xc06f3c
    fld dword ptr [eax + 0x70]
    call force_pc
force_pc:
    pop eax
    .byte 0xdc, 0x88
    .long gravity - force_pc
    fsubp st(1), st
    pop eax
    ret

drop_position:
    sub esp, 12
    mov eax, [esp + 20]
    call drop_pc
drop_pc:
    pop ecx
    .byte 0x8b, 0x91
    game_offset drop_pc, 0xc06f3c
    cvtss2sd xmm0, [edx + 0x70]

    cvtss2sd xmm1, [eax]
    mulsd xmm1, xmm0
    cvtsd2ss xmm1, xmm1
    movss [esp], xmm1

    movapd xmm1, xmm0
    .byte 0xf2, 0x0f, 0x5c, 0x89
    .long one - drop_pc
    .byte 0xf2, 0x0f, 0x59, 0x89
    .long half_gravity - drop_pc
    cvtss2sd xmm2, [eax + 4]
    addsd xmm1, xmm2
    mulsd xmm1, xmm0
    cvtsd2ss xmm1, xmm1
    movss [esp + 4], xmm1

    cvtss2sd xmm1, [eax + 8]
    mulsd xmm1, xmm0
    cvtsd2ss xmm1, xmm1
    movss [esp + 8], xmm1

    mov edx, [esp + 24]
    mov ecx, [esp + 16]
    mov eax, esp
    push edx
    push eax
    push ecx
    .byte 0xe8
    .long 0x407f63 - (BLOCK + (. - _frame_time) + 4)
    add esp, 24
    ret

.p2align 3, 0xcc
step_60:     .double 0.0166666666666666667
step_30:     .double 0.0333333333333333333
step_max:    .double 0.10
input_max:   .double 0.25
long_gap:    .double 0.75
adaptation:  .double 0.125
recovery:    .double 0.25
hz_30:       .double 30.0


gravity:      .double 10.0
half_gravity: .double 5.0
one:          .double 1.0
