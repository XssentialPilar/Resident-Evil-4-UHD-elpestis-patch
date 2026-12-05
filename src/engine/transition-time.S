.intel_syntax noprefix
.text
.equ BLOCK, 0x749920
.equ GLOBAL, 0xc06f3c
.equ FRAME_RATE, 0xc2b7a0
.equ MAIN_TASK, 0xc67d40
.equ CLOCK, 0x1785000
.equ SYS_ROOMJUMP, 0x01000000
.equ SYS_TRANS_STOP, 0x00100000
.equ SYS_SCREEN_STOP, 0x00000400
.equ STA_EVENT, 0x00001000

.globl _transition_time
_transition_time:
    .long transition_rate - _transition_time
    .long pace_transition - _transition_time
    .long commit_transition - _transition_time

.macro game_offset pc, address
    .long \address - (BLOCK + \pc - _transition_time)
.endm

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _transition_time) + 4)
.endm

# The incoming room's opening event can still hold the main task after
# Doordemo and RoomInit have exited. Ordinary room updates keep their pacing.
transition_rate:
    push ecx
    call rate_pc
rate_pc:
    pop ecx
    .byte 0x8b, 0x81
    game_offset rate_pc, GLOBAL
    test eax, eax
    jz no_guard
    cmp byte ptr [eax + 0x20], 4
    je guarded
    test dword ptr [eax + 0x54], SYS_ROOMJUMP
    jz no_guard
    cmp byte ptr [eax + 0x20], 2
    je guarded
    cmp byte ptr [eax + 0x20], 3
    jne no_guard
    test dword ptr [eax + 0x54], SYS_TRANS_STOP | SYS_SCREEN_STOP
    jnz guarded
    test dword ptr [eax + 0x501c], STA_EVENT
    jnz guarded
    .byte 0xf6, 0x81
    game_offset rate_pc, MAIN_TASK + 4
    .byte 0x80
    jz no_guard
guarded:
    mov eax, 60
    .byte 0x83, 0xb9
    game_offset rate_pc, FRAME_RATE
    .byte 30
    jne rate_ready
    mov eax, 30
rate_ready:
    pop ecx
    ret
no_guard:
    xor eax, eax
    pop ecx
    ret

pace_transition:
    push eax
    call transition_rate
    test eax, eax
    jz original_pace
    call pace_pc
pace_pc:
    pop eax
    .byte 0xdd, 0x80
    .long step_60 - pace_pc
    # The configured 30 FPS threshold is already in the frame.
    fld qword ptr [ebp - 0x18c]
    fcomi st, st(1)
    jae threshold_ready
    fstp st(0)
    jmp check_threshold
threshold_ready:
    fstp st(1)
check_threshold:
    pop eax
    fcomip st, st(1)
    jbe accepted
    jump_game 0x746b99
original_pace:
    pop eax
    jump_game 0x746b8f
accepted:
    jump_game 0x746ba7

# Event code sees exactly the authored 30 or 60 FPS step. The measured
# wall time remains available to the input and menu clocks.
commit_transition:
    push eax
    push ecx
    call transition_rate
    test eax, eax
    jz commit_done
    call commit_pc
commit_pc:
    pop ecx
    cmp eax, 30
    je load_30
    .byte 0xdd, 0x81
    .long step_60 - commit_pc
    jmp have_step
load_30:
    .byte 0xdd, 0x81
    .long step_30 - commit_pc
have_step:
    fcomi st, st(1)
    ja step_not_due
    .byte 0x8d, 0x89
    game_offset commit_pc, CLOCK
    fst qword ptr [ecx + 32]
    fsubp st(1), st
    fadd qword ptr [ecx]
    fadd qword ptr [ecx + 40]
    fstp qword ptr [ecx + 40]
    mov dword ptr [ecx], 0
    mov dword ptr [ecx + 4], 0
    fld qword ptr [ecx + 32]
    jmp commit_done
step_not_due:
    fstp st(0)
commit_done:
    pop ecx
    pop eax
    jump_game 0x654ad5

.p2align 3, 0xcc
step_60: .double 0.0166666666666666667
step_30: .double 0.0333333333333333333
