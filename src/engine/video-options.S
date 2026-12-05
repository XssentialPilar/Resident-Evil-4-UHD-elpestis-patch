.intel_syntax noprefix
.text
.equ BLOCK_VA, 0x746b04
.globl _video_options
_video_options:
    .long find_selection - _video_options
    .long store_selection - _video_options
    .long label_selection - _video_options
    .long pace_fixed_mode - _video_options

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK_VA + (. - _video_options) + 4)
.endm
.macro call_game target
    .byte 0xe8
    .long \target - (BLOCK_VA + (. - _video_options) + 4)
.endm

find_selection:
    call_game 0x40195b
    xor esi, esi
    cmp eax, 30
    je selection_found
    inc esi
    cmp eax, 60
    je selection_found
    inc esi
selection_found:
    jump_game 0x746576

store_selection:
    test esi, esi
    js auto_value
    cmp esi, 2
    je auto_value
    mov eax, 30
    cmp esi, 1
    jne selection_value
    mov eax, 60
    jmp selection_value
auto_value:
    xor eax, eax
selection_value:
    jump_game 0x7465c5

label_selection:
    mov ecx, [ebp - 0x10c]
    test ecx, ecx
    je label_auto
    jump_game 0x7450b8
label_auto:
    call position
position:
    pop edx
     .byte 0x8b, 0x8a
    .long 0x10bdd30 - BLOCK_VA - (position - _video_options)
     .byte 0x8d, 0x82
    .long label_hz - position
    test ecx, ecx
    jnz auto_format
     .byte 0x8d, 0x82
    .long label_generic - position
auto_format:
    push 0
    push 0
    push ecx
    push eax
     .byte 0x8d, 0x8a
    .long 0xc7a130 - BLOCK_VA - (position - _video_options)
    push ecx
    call_game 0x402db5
    jump_game 0x7450d6

pace_fixed_mode:
    fld qword ptr [ebp - 0x18c]
    fcomip st, st(1)
    jbe present
    fstp st(0)
    push 1
    call_game 0xa6b238
    jump_game 0x654a3a
present:
    jump_game 0x654ac0

label_hz:
    .asciz "MONITOR %u Hz"
label_generic:
    .asciz "MONITOR AUTO"
