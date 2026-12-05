.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0xac6000
.equ MODEL, 0xac6600 - IMAGE
.equ STATE, 0x1786700 - IMAGE
.equ OLD_REVERB, 0x1785c00 - IMAGE
.equ AUDIO, 0x1785300 - IMAGE
.equ GLOBAL, 0xc06f3c - IMAGE
.equ PLAYER, 0xc57054 - IMAGE
.equ MIDI_SLOTS, 0x12786b8 - IMAGE
.equ CUE_SLOTS, 0x127b890 - IMAGE
.equ SOUND_SLOTS, 0x1278c50 - IMAGE
.equ MOTION_AUDIO, 0x1787000 - IMAGE
.equ GET_TICK, 0x1710940 - IMAGE
.equ CO_CREATE, 0x1710d50 - IMAGE
.equ STATUS, 0x501c
.equ IN_GAME, 3
.equ SCREEN_OR_EVENT, 0x1c141000
.equ WORLD_SIZE, 28
.equ PATH_SIZE, 28
.equ EFFECT_UPDATES, 2140
.equ SAMPLE_RATE, 2148

.globl _acoustic_adapter
_acoustic_adapter:
    .long cover - _acoustic_adapter
    .long transform - _acoustic_adapter
    .long create_reverb - _acoustic_adapter
    .long remember_rate - _acoustic_adapter
    .long initial_parameters - _acoustic_adapter
    .long reflection_space - _acoustic_adapter
    .long authored_range - _acoustic_adapter
    .long stereo_send - _acoustic_adapter
    .long update_ambience - _acoustic_adapter
    .long start_sfx - _acoustic_adapter
    .long start_midi - _acoustic_adapter
    .long unique_event - _acoustic_adapter
    .long motion_event_esi - _acoustic_adapter
    .long motion_event_edi - _acoustic_adapter
    .long footstep_event - _acoustic_adapter

.macro game_branch op, target
    .byte \op
    .long \target - (BLOCK + (. - _acoustic_adapter) + 4)
.endm

.macro load_base
    call 1f
1:
    pop ebx
    .byte 0x81, 0xeb
    .long BLOCK + (1b - _acoustic_adapter) - IMAGE
.endm

.macro local_ptr reg, modrm, label
    .byte 0x8d, \modrm
    .long BLOCK + (\label - _acoustic_adapter) - IMAGE
.endm

.macro model_call entry
    lea eax, [ebx + MODEL]
    add eax, [eax + \entry]
    call eax
.endm

build_world:
    lea eax, [ebx + 0x4071ee - IMAGE]
    mov [ecx], eax
    lea eax, [ebx + 0xbf9a7c - IMAGE]
    mov [ecx + 4], eax
    mov eax, [ebx + GET_TICK]
    test eax, eax
    jnz 1f
    local_ptr eax, 0x83, zero_tick
1:
    mov [ecx + 8], eax
    lea eax, [ebx + STATE]
    mov [ecx + 16], eax
    xor eax, eax
    mov [ecx + 12], eax
    mov [ecx + 20], eax
    mov [ecx + 24], eax
    mov eax, [ebx + GLOBAL]
    test eax, eax
    jz 2f
    cmp byte ptr [eax + 0x20], IN_GAME
    jne 3f
    test dword ptr [eax + STATUS], SCREEN_OR_EVENT
    jnz 3f
    lea edx, [eax + 0x74]
    mov [ecx + 24], edx
    movzx eax, word ptr [eax + 0x4fac]
    mov [ecx + 20], eax
2:
    mov eax, [ebx + PLAYER]
    test eax, eax
    jz 3f
    add eax, 0x94
    mov [ecx + 12], eax
3:
    ret

zero_tick:
    xor eax, eax
    ret

cover:
    # The gain hook already owns a valid cue sample and its smoothing state.
    mov edx, [esp]
    sub esp, WORLD_SIZE + PATH_SIZE
    mov ecx, esp
    push edx
    call build_world
    pop edx
    cmp dword ptr [esp + 12], 0
    je .Loriginal_cover
    lea eax, [esp + WORLD_SIZE]
    mov ecx, esp
    push eax
    local_ptr eax, 0x83, tuning
    push eax
    push ecx
    push edx
    model_call 0
    add esp, 16
    mov eax, [esp + WORLD_SIZE + 16]
    movss xmm0, dword ptr [esp + WORLD_SIZE + 12]
    mov [ebx + AUDIO + 0x48], eax
    inc dword ptr [ebx + AUDIO + 0x0c]
    test eax, eax
    jz 1f
    inc dword ptr [ebx + AUDIO + 0x10]
1:
    add esp, WORLD_SIZE + PATH_SIZE
    game_branch 0xe9, 0x94feb8
.Loriginal_cover:
    add esp, WORLD_SIZE + PATH_SIZE
    mov eax, 0x43e10000
    game_branch 0xe9, 0x94fdd2

transform:
    # This native transform determines bearing. Distance still uses the true
    # source in ESI. The acoustic path substitutes only the sound's arrival.
    push ebx
    load_base
    mov eax, [ebp + 4]
    sub eax, ebx
    cmp eax, 0x96e3b0 - IMAGE
    je .Lpath_transform
    cmp eax, 0x970754 - IMAGE
    je .Lpath_transform
    cmp eax, 0x97078c - IMAGE
    jne .Loriginal_transform
.Lpath_transform:
    sub esp, WORLD_SIZE + PATH_SIZE
    mov ecx, esp
    call build_world
    lea eax, [esp + WORLD_SIZE]
    mov ecx, esp
    push eax
    local_ptr eax, 0x83, tuning
    push eax
    push ecx
    push dword ptr [esp + 4 + WORLD_SIZE + PATH_SIZE + 8 + 12]
    model_call 0
    add esp, 16
    cmp dword ptr [esp + WORLD_SIZE + 16], 2
    jb .Lrestore_transform
    lea edx, [esp + WORLD_SIZE]
    push dword ptr [esp + 4 + WORLD_SIZE + PATH_SIZE + 12]
    push edx
    push dword ptr [esp + 4 + WORLD_SIZE + PATH_SIZE + 4 + 8]
    game_branch 0xe8, 0x404c3c
    add esp, 12
    add esp, WORLD_SIZE + PATH_SIZE
    pop ebx
    ret
.Lrestore_transform:
    add esp, WORLD_SIZE + PATH_SIZE
.Loriginal_transform:
    pop ebx
    game_branch 0xe9, 0x404c3c

create_reverb:
    mov dword ptr [ebx + STATE + EFFECT_UPDATES], 0
    lea eax, [edi + 16]
    push eax
    local_ptr eax, 0x83, unknown_iid
    push eax
    push 1
    push 0
    local_ptr eax, 0x83, reverb_clsid
    push eax
    call dword ptr [ebx + CO_CREATE]
    game_branch 0xe9, 0x69a365

remember_rate:
    mov edx, [esp + 8]
    mov eax, 48000
    cmp edx, eax
    cmova edx, eax
    mov eax, 24000
    cmp edx, eax
    cmovb edx, eax
    mov [ebx + STATE + SAMPLE_RATE], edx
    mov eax, [edi + 16]
    game_branch 0xe9, 0x69a380

initial_parameters:
    local_ptr edx, 0x93, defaults
    push 0
    push 52
    game_branch 0xe9, 0x69a3cd

authored_range:
    push ebx
    push edi
    movzx edi, al
    push dword ptr [esp + 12]
    game_branch 0xe8, 0x9eca0c
    add esp, 4
    movzx eax, al
    load_base
    mov edx, [ebx + GLOBAL]
    test edx, edx
    jz .Lrange_done
    cmp byte ptr [edx + 0x20], IN_GAME
    jne .Lrange_done
    test dword ptr [edx + STATUS], SCREEN_OR_EVENT
    jnz .Lrange_done
    mov edx, [esp + 8]
    sub edx, ebx
    cmp edx, 0x96e4cd - IMAGE
    ja .Lrange_apply
    cmp dword ptr [ebp + 0x10], 0
    je .Lrange_done
.Lrange_apply:
    push edi
    push eax
    push dword ptr [esp + 20]
    model_call 12
    add esp, 12
.Lrange_done:
    pop edi
    pop ebx
    ret

stereo_send:
    local_ptr eax, 0x83, wet_coefficients
    ret

reflection_space:
    push ebx
    push esi
    push edi
    mov esi, ecx
    load_base
    lea edi, [ebx + OLD_REVERB]
    cmp dword ptr [edi + 8], 0
    je .Lroom_done
    call dword ptr [ebx + GET_TICK]
    mov edx, eax
    sub edx, [edi + 20]
    cmp edx, 48
    jb .Lroom_done
    mov [edi + 20], eax
    sub esp, WORLD_SIZE
    mov ecx, esp
    call build_world
    test esi, esi
    jnz 1f
    mov [esp + 12], esi
1:
    mov ecx, esp
    local_ptr eax, 0x83, tuning
    push eax
    push ecx
    push dword ptr [ecx + 12]
    model_call 4
    add esp, 12
    mov ecx, esp
    lea eax, [edi + 24]
    push eax
    local_ptr eax, 0x83, defaults
    push eax
    local_ptr eax, 0x83, tuning
    push eax
    push ecx
    push dword ptr [edi + 8]
    model_call 8
    add esp, WORLD_SIZE + 20
    inc dword ptr [edi + 36]
.Lroom_done:
    pop edi
    pop esi
    pop ebx
    ret

update_ambience:
    push ebx
    load_base
    push dword ptr [ebx + AUDIO]
    lea eax, [ebx + CUE_SLOTS]
    push eax
    lea eax, [ebx + MIDI_SLOTS]
    push eax
    lea eax, [ebx + STATE]
    push eax
    model_call 16
    add esp, 16
    pop ebx
    game_branch 0xe9, 0x4098ef

start_sfx:
    push ebx
    push dword ptr [esp]
    load_base
    lea eax, [ebx + STATE]
    push eax
    model_call 20
    add esp, 8
    pop ebx
    test eax, eax
    jns 1f
    mov dword ptr [esi + 0x0c], 0
1:
    pop ebx
    mov ecx, [ebp - 4]
    xor ecx, ebp
    game_branch 0xe9, 0x9776f3

start_midi:
    push dword ptr [esp + 12]
    push dword ptr [esp + 12]
    push dword ptr [esp + 12]
    game_branch 0xe8, 0x401d0c
    add esp, 12
    push ebx
    load_base
    push edi
    lea eax, [ebx + STATE]
    push eax
    model_call 20
    add esp, 8
    pop ebx
    ret

unique_event:
    push eax
    push ecx
    push edx
    push ebx
    load_base
    lea eax, [ebx + CUE_SLOTS]
    push eax
    lea eax, [ebx + SOUND_SLOTS]
    push eax
    push dword ptr [esp + 20]
    lea eax, [ebx + STATE]
    push eax
    model_call 24
    add esp, 16
    test eax, eax
    pop ebx
    pop edx
    pop ecx
    pop eax
    jnz .Lalready_active
    push ebp
    mov ebp, esp
    push ecx
    push ebx
    push esi
    game_branch 0xe9, 0x97d4e6
.Lalready_active:
    ret

motion_event_esi:
    push esi
    jmp motion_event

motion_event_edi:
    push edi
motion_event:
    push ebx
    load_base
    mov eax, [ebx + GET_TICK]
    test eax, eax
    jz .Lmotion_play
    call eax
    mov edx, [esp + 4]
    push eax
    push dword ptr [edx + 0x290]
    push dword ptr [esp + 16]
    push edx
    lea eax, [ebx + MOTION_AUDIO]
    push eax
    model_call 28
    add esp, 20
    test eax, eax
    jz .Lmotion_duplicate
.Lmotion_play:
    pop ebx
    add esp, 4
    game_branch 0xe9, 0x40adc1
.Lmotion_duplicate:
    pop ebx
    add esp, 4
    xor eax, eax
    ret

footstep_event:
    push ebx
    load_base
    mov eax, [ebx + GET_TICK]
    test eax, eax
    jz .Lfootstep_play
    call eax
    push eax
    movzx eax, word ptr [ebp + 0x0c]
    push eax
    push dword ptr [ebp + 0x10]
    lea eax, [ebx + MOTION_AUDIO]
    push eax
    model_call 32
    add esp, 16
    test eax, eax
    jz .Lfootstep_duplicate
.Lfootstep_play:
    pop ebx
    mov eax, [ebp + 0x10]
    lea edi, [ebp + 0x0c]
    game_branch 0xe9, 0x96e2cf
.Lfootstep_duplicate:
    pop ebx
    game_branch 0xe9, 0x96e2c0

.p2align 2
tuning:
    .float 1, .5, .001, 1500, 96, 8500, 20000, 4500
    .float 380, 850, 1550, 2900, 4600, 620
    .float .015, .32, .48, 1700
    # Eyring factor 0.161 / -log(1 - 0.24), using a nominal absorption.
    .float .587, 2.8, .18, .18, 343
    .float .30, .81, 2, 85, 100, .4, 3.281

wet_coefficients:
    .float .20, .20

defaults:
    .float 100
    .long 12
    .byte 12, 0, 7, 23, 9, 23, 10, 12, 8, 4, 4, 6
    .float 5000, -3, -5, -11, -6, .5, 85, 24

reverb_clsid:
    .long 0x6a93130e
    .short 0x1d53, 0x41d1
    .byte 0xa9, 0xcf, 0xe7, 0x58, 0x80, 0x0b, 0xb1, 0x79
unknown_iid:
    .long 0
    .short 0, 0
    .byte 0xc0, 0, 0, 0, 0, 0, 0, 0x46
