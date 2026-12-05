.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0x9ec800
.equ STATE, 0x1785380 - IMAGE
.equ CLOCK_RESETS, 0x178503c - IMAGE
.equ GAME, 0xc06f3c - IMAGE
.equ PLAYER, 0xc57054 - IMAGE
.equ TRACKER, 0x1223a7c - IMAGE
.equ POSITIONAL_CODE, 0x94fc78 - IMAGE
.equ AUDIO, 0x1785300 - IMAGE
.equ QUEUE_LOCK, 0x126e678 - IMAGE
.equ ENTER_LOCK, 0x17108d4 - IMAGE
.equ LEAVE_LOCK, 0x17108d8 - IMAGE
.equ QPC, 0x17108a0 - IMAGE
.equ SET_EVENT, 0x17108b0 - IMAGE
.equ WAIT_EVENT, 0x17108e0 - IMAGE
.equ AUDIO_EVENT, 0x127c4b4 - IMAGE
.equ AUDIO_ALIVE, 0xc2dbec - IMAGE
.equ PRODUCER_TIME, 40
.equ PEAK_WAIT, 56
.equ WAIT_COUNT, 60
.equ WAIT_TOTAL, 64
.equ WAKE_COUNT, 72
.equ FRAME, 0x530c
.equ TIMESTEP, 0x70

.globl _audio_time
_audio_time:
    .long countdown - _audio_time
    .long cut_boundary - _audio_time
    .long dispatch_pending - _audio_time
    .long distance_origin - _audio_time
    .long authored_distance - _audio_time
    .long publish_request - _audio_time
    .long wait_for_request - _audio_time

.macro load_base reg, modrm
    call 1f
1:
    pop \reg
    .byte 0x81, \modrm
    .long BLOCK + (1b - _audio_time) - IMAGE
.endm

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _audio_time) + 4)
.endm
countdown:
    # ESE counts 64 units per 30 Hz tick. Preserve the fraction once per
    # scheduler frame and use the same decrement for every active timer.
    push ebx
    push esi
    load_base ebx, 0xeb
    lea esi, [ebx + STATE]
    mov eax, [ebx + GAME]
    mov edx, [eax + FRAME]
    cmp dword ptr [esi], 0
    je .Lreset_phase
    cmp edx, [esi + 4]
    je .Lapply_countdown
    mov ebx, [ebx + CLOCK_RESETS]
    cmp ebx, [esi + 8]
    jne .Lclear_phase
    sub edx, [esi + 4]
    cmp edx, 1
    je .Lnext_countdown
.Lclear_phase:
    mov dword ptr [esi + 12], 0
    jmp .Lremember_frame
.Lreset_phase:
    mov dword ptr [esi], 1
    mov ebx, [ebx + CLOCK_RESETS]
.Lremember_frame:
    mov [esi + 8], ebx
.Lnext_countdown:
    mov edx, [eax + FRAME]
    mov [esi + 4], edx
    movss xmm0, dword ptr [eax + TIMESTEP]
    mov edx, 0x42800000
    movd xmm1, edx
    mulss xmm0, xmm1
    addss xmm0, dword ptr [esi + 12]
    cvttss2si edx, xmm0
    cvtsi2ss xmm1, edx
    subss xmm0, xmm1
    movss dword ptr [esi + 12], xmm0
    mov [esi + 16], edx
    add [esi + 20], edx
.Lapply_countdown:
    movzx eax, word ptr [ecx]
    mov edx, [esp + 12]
    mov [edx], ax
    sub eax, [esi + 16]
    xor ebx, ebx
    test eax, eax
    cmovs eax, ebx
    mov [ecx], ax
    mov eax, edx
    pop esi
    pop ebx
    ret 8

cut_boundary:
    # A rendered EVD cut can end between two real frames. Keep the time
    # already elapsed in the next cut, including after a long render frame.
    movss xmm0, dword ptr [ecx + 0x98]
    cvtsi2ss xmm1, dword ptr [edx]
    subss xmm0, xmm1
    xorps xmm1, xmm1
    maxss xmm0, xmm1
    movss dword ptr [ecx + 0x98], xmm0
    push eax
    load_base eax, 0xe8
    inc dword ptr [eax + STATE + 24]
    addss xmm0, dword ptr [eax + STATE + 28]
    movss dword ptr [eax + STATE + 28], xmm0
    pop eax
    ret

dispatch_pending:
    # Publish the producer and consumer indices as one operation under the
    # same critical section used by command writers. Drain the published
    # queue immediately and keep XACT calls outside that critical section.
    push esi
    push edi
    load_base esi, 0xee
    lea eax, [esi + QUEUE_LOCK]
    push eax
    call dword ptr [esi + ENTER_LOCK]
    mov eax, [ebx + 0x18]
    lea edi, [esi + STATE + PRODUCER_TIME + eax*8]
    mov [ebx + 0x1c], eax
    xor eax, 1
    mov [ebx + 0x18], eax
    inc dword ptr [esi + STATE + 32]
    mov eax, [edi]
    or eax, [edi + 4]
    jz .Lrelease_queue
    sub esp, 8
    push esp
    call dword ptr [esi + QPC]
    test eax, eax
    mov eax, [esp]
    mov edx, [esp + 4]
    jz .Ldrop_timestamp
    sub eax, [edi]
    sbb edx, [edi + 4]
    test edx, edx
    jne .Ldrop_timestamp
    inc dword ptr [esi + STATE + WAIT_COUNT]
    add [esi + STATE + WAIT_TOTAL], eax
    adc dword ptr [esi + STATE + WAIT_TOTAL + 4], 0
    cmp eax, [esi + STATE + PEAK_WAIT]
    jbe .Ldrop_timestamp
    mov [esi + STATE + PEAK_WAIT], eax
.Ldrop_timestamp:
    add esp, 8
    mov dword ptr [edi], 0
    mov dword ptr [edi + 4], 0
.Lrelease_queue:
    lea eax, [esi + QUEUE_LOCK]
    push eax
    call dword ptr [esi + LEAVE_LOCK]
    pop edi
    pop esi
    jump_game 0x97cee0

distance_origin:
    mov ebx, [ebp - 0x9c]
    lea ecx, [edi + 0x118]         # Camera position for scripted viewpoints.
    cmp byte ptr [edi + 0x20], 3
    jne .Lcinematic_distance
    test dword ptr [edi + 0x501c], 0x14101000  # Cinescope alone is a gameplay display flag.
    jnz .Lcinematic_distance
    load_base eax, 0xe8
    mov eax, [eax + PLAYER]
    test eax, eax
    jz .Lcinematic_distance
    lea ecx, [eax + 0x94]         # Leon is the acoustic listener during play.
    mov eax, ecx
.Lsample_distance:
    push ecx
    push eax
    load_base eax, 0xe8
    lea edx, [eax + 0x69a290 - IMAGE]
    add edx, [edx + 12]
    pop ecx
    call edx
    pop ecx
    jmp .Ldistance_ready
.Lcinematic_distance:
    xor eax, eax
    jmp .Lsample_distance
.Ldistance_ready:
    test ebx, ebx
    jump_game 0x96cba0

authored_distance:
    # Preserve the close-field shape. Below the curve lookup, stretch
    # exactly one distance axis so the original levels stay continuous.
    push ecx
    load_base edx, 0xea
    mov edx, [edx + GAME]
    test edx, edx
    jz .Lauthored_curve_available
    cmp byte ptr [edx + 0x20], 3
    jne .Lauthored_curve_available
    test dword ptr [edx + 0x501c], 0x14101000
    jnz .Lauthored_curve_available
    movsx ecx, cl
    test ecx, ecx
    js .Lmissing_curve
    load_base edx, 0xea
    mov edx, [edx + TRACKER]
    test edx, edx
    jz .Lmissing_curve
    mov edx, [edx + 0x8c]
    test edx, edx
    jz .Lmissing_curve
    cmp dword ptr [edx + ecx*4 + 0xc0], 0
    je .Lmissing_curve
.Lauthored_curve_available:
    pop ecx
    movss xmm0, dword ptr [esp + 4]
    mov edx, 0x453b8000           # Start opening the range at 3000 units.
    movd xmm1, edx
    ucomiss xmm0, xmm1
    jbe .Lauthored_distance_ready
    subss xmm0, xmm1
    mov edx, 0x3f400000           # Original falloff beyond this point runs at 75% of world distance.
    movd xmm2, edx
    mulss xmm0, xmm2
    addss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
.Lauthored_distance_ready:
    jump_game 0x96dbd0
.Lmissing_curve:
    pop ecx
    movzx eax, al
    test eax, eax
    jz .Lno_curve_gain
    cmp eax, 127
    ja .Lno_curve_gain
    cmp dword ptr [esp + 4], 0x49742400
    ja .Lno_curve_gain
    load_base edx, 0xea
    inc dword ptr [edx + AUDIO + 0x78]
    lea edx, [edx + POSITIONAL_CODE]
    add edx, [edx + 20]
    push eax
    push dword ptr [esp + 8]
    call edx
    add esp, 4
    pop eax
    cvtsi2ss xmm1, eax
    mulss xmm0, xmm1
    mov eax, 0x3f000000
    movd xmm1, eax
    addss xmm0, xmm1
    cvttss2si eax, xmm0
    test eax, eax
    jnz .Lno_curve_gain
    inc eax
.Lno_curve_gain:
    ret

publish_request:
    add esp, 8
    pushad
    load_base ebx, 0xeb
    mov eax, [esi + 0x18]         # Producer index, protected by the native lock.
    lea ecx, [ebx + STATE + PRODUCER_TIME + eax*8]
    mov eax, [ecx]
    or eax, [ecx + 4]
    jnz .Lpublished
    push ecx
    call dword ptr [ebx + QPC]
    mov ecx, [ebx + AUDIO_EVENT]
    test ecx, ecx
    jz .Lpublished
    push ecx
    call dword ptr [ebx + SET_EVENT]
.Lpublished:
    popad
    xor esi, esi
    jump_game 0x97bd3e

wait_for_request:
    push ebx
    load_base ebx, 0xeb
    mov eax, [ebx + AUDIO_EVENT]
    test eax, eax
    jz .Llegacy_wait
    push 3
    push eax
    call dword ptr [ebx + WAIT_EVENT]
    cmp eax, -1
    je .Llegacy_wait
    test eax, eax
    jnz .Lcheck_audio_thread
    inc dword ptr [ebx + STATE + WAKE_COUNT]
    jmp .Lcheck_audio_thread
.Llegacy_wait:
    push 3
    call esi
.Lcheck_audio_thread:
    cmp dword ptr [ebx + AUDIO_ALIVE], 0
    pop ebx
    jump_game 0x97b846
