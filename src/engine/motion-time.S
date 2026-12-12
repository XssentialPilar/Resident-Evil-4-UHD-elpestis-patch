
.intel_syntax noprefix
.text
.equ BLOCK, 0x746bd0
.equ BLEND_STATE, 0x177d000
.globl _motion_time
_motion_time:
    .long reset_blend - _motion_time
    .long update_blend - _motion_time
    .long blend_root - _motion_time
    .long turn_left - _motion_time
    .long turn_right - _motion_time

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _motion_time) + 4)
.endm
.macro address_from reg, pc, va
    .long \va - BLOCK - (\pc - _motion_time)
.endm

# The game publishes duration and remaining ticks as bytes. Store the
# fractional remainder separately, keyed by motion instance and original state.
# EDX = motion, EAX = state slot. Preserves EDX and EBX.
blend_slot:
    mov ecx, edx
    push edx
    shr edx, 9
    xor ecx, edx
    pop edx
    and ecx, 0x7ff0
    call table_pc
table_pc:
    pop eax
    .byte 0x8d, 0x80
    address_from eax, table_pc, BLEND_STATE
    # Keep up to 16 colliding fractional counters. A reset can leave a
    # hole before a live entry, so always check for an exact match first.
    push ebx
    push edi
    push esi
    lea edi, [eax + ecx]
    mov ebx, 16
slot_probe:
    lea esi, [eax + ecx]
    cmp [esi], edx
    je slot_found
    cmp dword ptr [edi], 0
    je slot_advance
    cmp dword ptr [esi], 0
    je slot_candidate
    # Prefer the oldest frame stamp when the probe range is full.
    push ecx
    mov ecx, [esi + 8]
    sub ecx, [edi + 8]
    pop ecx
    jns slot_advance
slot_candidate:
    mov edi, esi
slot_advance:
    add ecx, 16
    and ecx, 0x7ff0
    dec ebx
    jnz slot_probe
    mov esi, edi
slot_found:
    mov eax, esi
    pop esi
    pop edi
    pop ebx
    ret

reset_blend:
    mov [esi + 0xc4], al
    mov [esi + 0xc5], al
    push eax
    push ecx
    push edx
    mov edx, esi
    call blend_slot
    cmp [eax], edx
    jne reset_done
    mov dword ptr [eax], 0
reset_done:
    pop edx
    pop ecx
    pop eax
    jump_game 0x661710

# Return remaining time in XMM0 and the current engine frame in ECX.
# Root-motion sampling uses the same value before or after the pose update.
blend_next:
    call blend_slot
    push ebx
    call next_pc
next_pc:
    pop ecx
    .byte 0x8b, 0x99
    address_from ebx, next_pc, 0xc06f3c
    movss xmm1, [ebx + 0x70]
    .byte 0x83, 0xb9
    address_from ecx, next_pc, 0xc2b7a0
    .byte 30
    je step_ready
    addss xmm1, xmm1
step_ready:
    pxor xmm2, xmm2
    maxss xmm1, xmm2
    mov ecx, [ebx + 0x530c]
    movzx ebx, word ptr [edx + 0xc4]
    cmp [eax], edx
    jne first_update
    cmp [eax + 4], ebx
    jne first_update
    movss xmm0, [eax + 12]
    cmp [eax + 8], ecx
    je blend_next_done
    jmp apply_step
first_update:
    shr ebx, 8
    cvtsi2ss xmm0, ebx
apply_step:
    subss xmm0, xmm1
    maxss xmm0, xmm2
blend_next_done:
    pop ebx
    ret

update_blend:
    call blend_next
    mov [eax], edx
    mov [eax + 8], ecx
    movss [eax + 12], xmm0
    cvttss2si ecx, xmm0
    cvtsi2ss xmm1, ecx
    ucomiss xmm1, xmm0
    adc ecx, 0
    mov [edx + 0xc5], cl
    movzx ecx, word ptr [edx + 0xc4]
    mov [eax + 4], ecx
    call blend_weight
    movss [ebp - 0xe4], xmm0
    mov esi, [edi + 0xf4]
    jump_game 0x65f366

blend_root:
    push edx
    mov edx, esi
    call blend_next
    ucomiss xmm0, xmm2
    jbe root_finished
    call blend_weight
    movss [ebp - 0x50], xmm0
    pop edx
    jump_game 0x6628b0
root_finished:
    pop edx
    jump_game 0x6628e0

# 1 - remaining / duration. A zero-length blend is already complete.
blend_weight:
    movzx ecx, byte ptr [edx + 0xc4]
    test ecx, ecx
    jnz weight_divide
    pxor xmm0, xmm0
    jmp weight_result
weight_divide:
    cvtsi2ss xmm1, ecx
    divss xmm0, xmm1
weight_result:
    mov ecx, 0x3f800000
    movd xmm1, ecx
    subss xmm1, xmm0
    maxss xmm1, xmm2
    movaps xmm0, xmm1
    ret

turn_left:
    call turn_step
    fsubp st(1), st
    ret
turn_right:
    call turn_step
    faddp st(1), st
    ret
turn_step:
    push eax
    push edx
    call turn_pc
turn_pc:
    pop edx
    .byte 0x8b, 0x82
    address_from eax, turn_pc, 0xc06f3c
    fld dword ptr [eax + 0x70]
    .byte 0xd8, 0x8a
    address_from edx, turn_pc, 0xc666ec
    pop edx
    pop eax
    ret
