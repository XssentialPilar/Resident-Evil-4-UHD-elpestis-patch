.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0x69a290
.equ STATE, 0x1785c00 - IMAGE
.equ ENGINE, 0x127c4b8 - IMAGE
.equ PARAMETERS, 0x127c4d0 - IMAGE
.equ CO_CREATE, 0x1710d50 - IMAGE
.equ LOAD_LIBRARY, 0x1710840 - IMAGE
.equ GET_FUNCTION, 0x17109f4 - IMAGE
.equ FREE_LIBRARY, 0x171088c - IMAGE
.equ GET_TICK, 0x1710940 - IMAGE
.equ SCENE_MESH, 0xbf9a7c - IMAGE
.equ MIXER, 0
.equ MASTER, 4
.equ WET, 8
.equ MODULE, 12
.equ EFFECT, 16
.equ LAST_TICK, 20
.equ LEVEL, 24
.equ ROUTED, 28
.equ ROUTE_ERRORS, 32
.equ SCENE_UPDATES, 36
.equ INIT_STATUS, 40
.equ SLOTS, 64

.globl _reflection_audio
_reflection_audio:
    .long initialize - _reflection_audio
    .long shutdown - _reflection_audio
    .long reset_cue - _reflection_audio
    .long _reflection_space - _reflection_audio
submit_matrix:
    jmp cue_matrix
    .p2align 2

.macro load_base
    call 1f
1:
    pop ebx
    .byte 0x81, 0xeb
    .long BLOCK + (1b - _reflection_audio) - IMAGE
.endm

.macro local_ptr reg, label
    .ifc \reg,eax
        .byte 0x8d, 0x83
    .endif
    .ifc \reg,ecx
        .byte 0x8d, 0x8b
    .endif
    .ifc \reg,edx
        .byte 0x8d, 0x93
    .endif
    .long BLOCK + (\label - _reflection_audio) - IMAGE
.endm

.macro call_game target
    .byte 0xe8
    .long \target - (BLOCK + (. - _reflection_audio) + 4)
.endm

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _reflection_audio) + 4)
.endm

.macro method object, displacement
    mov eax, [\object]
    push \object
    call dword ptr [eax + \displacement]
.endm

initialize:
    push ebx
    push esi
    push edi
    load_base
    lea edi, [ebx + STATE]
    lea esi, [ebx + PARAMETERS]
    cmp dword ptr [edi + WET], 0
    jne .Linitialize_xact
    push edi
    local_ptr eax, mixer_iid
    push eax
    push 1
    push 0
    local_ptr eax, mixer_clsid
    push eax
    call dword ptr [ebx + CO_CREATE]
    test eax, eax
    js .Lgraph_failed
    mov ecx, [edi + MIXER]
    push -1
    push 0
    method ecx, 20
    test eax, eax
    js .Lgraph_failed
    lea eax, [edi + MASTER]
    mov ecx, [edi + MIXER]
    push 0
    push 0
    push 0
    push 0
    push 0
    push eax
    method ecx, 40
    test eax, eax
    js .Lgraph_failed
    push 0x800
    push 0
    local_ptr eax, effect_module
    push eax
    call dword ptr [ebx + LOAD_LIBRARY]
    mov [edi + MODULE], eax
    test eax, eax
    jz .Lload_failed
    local_ptr ecx, effect_factory
    push ecx
    push eax
    call dword ptr [ebx + GET_FUNCTION]
    test eax, eax
    jz .Lload_failed
    lea ecx, [edi + EFFECT]
    local_ptr edx, effect_clsid
    push ecx
    push edx
    call eax
    add esp, 8
    test eax, eax
    js .Lgraph_failed
    sub esp, 24
    mov ecx, [edi + MASTER]
    push esp
    method ecx, 0
    mov edx, [esp + 8]
    mov eax, [edi + EFFECT]
    mov [esp], eax
    mov dword ptr [esp + 4], 1
    mov dword ptr [esp + 8], 1
    mov dword ptr [esp + 12], 1
    mov [esp + 16], esp
    lea eax, [esp + 12]
    mov ecx, [edi + MIXER]
    push eax
    push 0
    push 1
    push 0
    push edx
    push 1
    lea eax, [edi + WET]
    push eax
    method ecx, 36
    add esp, 24
    test eax, eax
    js .Lgraph_failed
    mov ecx, [edi + WET]
    local_ptr edx, echo_parameters
    push 0
    push 12
    push edx
    push 0
    method ecx, 24
    test eax, eax
    js .Lgraph_failed
    mov ecx, [edi + WET]
    push 0
    push 0
    method ecx, 48
    test eax, eax
    js .Lgraph_failed
    mov eax, [edi + MIXER]
    mov [esi + 36], eax
    mov eax, [edi + MASTER]
    mov [esi + 40], eax
    mov dword ptr [edi + INIT_STATUS], 1
    jmp .Linitialize_xact
.Lload_failed:
    mov eax, 0x80004005
.Lgraph_failed:
    mov [edi + INIT_STATUS], eax
    call release_graph
.Linitialize_xact:
    mov ecx, [ebx + ENGINE]
    push esi
    method ecx, 24
    test eax, eax
    jns .Linit_done
    cmp dword ptr [edi + WET], 0
    je .Linit_done
    mov [edi + INIT_STATUS], eax
    mov ecx, [ebx + ENGINE]
    method ecx, 28
    call release_graph
    mov ecx, [ebx + ENGINE]
    push esi
    method ecx, 24
.Linit_done:
    pop edi
    pop esi
    pop ebx
    ret

shutdown:
    push ebx
    push esi
    push edi
    load_base
    lea edi, [ebx + STATE]
    lea esi, [ebx + PARAMETERS]
    mov ecx, [ebx + ENGINE]
    method ecx, 28
    call release_graph
    pop edi
    pop esi
    pop ebx
    ret

release_graph:
    xor eax, eax
    mov [esi + 36], eax
    mov [esi + 40], eax
    mov ecx, [edi + WET]
    mov [edi + WET], eax
    test ecx, ecx
    jz .Lrelease_master
    method ecx, 72
.Lrelease_master:
    mov ecx, [edi + MASTER]
    mov dword ptr [edi + MASTER], 0
    test ecx, ecx
    jz .Lrelease_mixer
    method ecx, 72
.Lrelease_mixer:
    mov ecx, [edi + MIXER]
    mov dword ptr [edi + MIXER], 0
    test ecx, ecx
    jz .Lrelease_effect
    method ecx, 8
.Lrelease_effect:
    mov ecx, [edi + EFFECT]
    mov dword ptr [edi + EFFECT], 0
    test ecx, ecx
    jz .Lrelease_library
    method ecx, 8
.Lrelease_library:
    mov eax, [edi + MODULE]
    mov dword ptr [edi + MODULE], 0
    test eax, eax
    jz .Lrelease_done
    push eax
    call dword ptr [ebx + FREE_LIBRARY]
.Lrelease_done:
    xor eax, eax
    mov dword ptr [edi + LAST_TICK], eax
    mov dword ptr [edi + LEVEL], eax
    push edi
    lea edi, [edi + SLOTS]
    mov ecx, 96
    rep stosd
    pop edi
    ret

reset_cue:
    push ebx
    load_base
    mov dword ptr [ebx + STATE + SLOTS + eax*4], 0
    mov [ebx + ecx + 0x127b890 - IMAGE], eax
    pop ebx
    ret

cue_matrix:
    push ebx
    push esi
    push edi
    load_base
    lea esi, [ebx + STATE]
    mov edi, [esp + 16]             # Positional cue.
    cmp dword ptr [esi + WET], 0
    je .Loriginal_matrix
    cmp dword ptr [esp + 20], 1
    jne .Loriginal_matrix
    mov eax, [ebp + 8]              # Native cue index.
    cmp eax, 96
    jae .Loriginal_matrix
    lea eax, [esi + SLOTS + eax*4]
    cmp dword ptr [eax], 1
    je .Ldry_matrix
    cmp dword ptr [eax], -1
    je .Loriginal_matrix
    sub esp, 28
    mov [esp + 24], eax
    mov dword ptr [esp], 2
    lea eax, [esp + 8]
    mov [esp + 4], eax
    mov dword ptr [esp + 8], 0
    mov eax, [esi + MASTER]
    mov [esp + 12], eax
    mov dword ptr [esp + 16], 0
    mov eax, [esi + WET]
    mov [esp + 20], eax
    push esp
    method edi, 40
    test eax, eax
    js .Lroute_rejected
    local_ptr eax, wet_send
    push eax
    push 1
    push 1
    push dword ptr [esi + WET]
    method edi, 44
    test eax, eax
    js .Lreset_route
    mov eax, [esp + 24]
    mov dword ptr [eax], 1
    inc dword ptr [esi + ROUTED]
    add esp, 28
.Ldry_matrix:
    push dword ptr [esp + 28]
    push dword ptr [esp + 28]
    push 1
    push dword ptr [esi + MASTER]
    method edi, 44
    test eax, eax
    jns .Lmatrix_done
    push 0
    method edi, 40
    mov eax, [ebp + 8]
    mov dword ptr [esi + SLOTS + eax*4], -1
    inc dword ptr [esi + ROUTE_ERRORS]
    jmp .Loriginal_matrix
.Lreset_route:
    push 0
    method edi, 40
.Lroute_rejected:
    mov eax, [esp + 24]
    mov dword ptr [eax], -1
    inc dword ptr [esi + ROUTE_ERRORS]
    add esp, 28
.Loriginal_matrix:
    mov eax, [edi]
    mov eax, [eax + 16]
    pop edi
    pop esi
    pop ebx
    jmp eax
.Lmatrix_done:
    pop edi
    pop esi
    pop ebx
    ret 16

.p2align 2
.globl _reflection_space
_reflection_space:
    # Called from the main simulation with Leon's coordinates.
    push ebx
    push esi
    push edi
    load_base
    lea edi, [ebx + STATE]
    cmp dword ptr [edi + WET], 0
    je .Lspace_done
    mov esi, ecx
    call dword ptr [ebx + GET_TICK]
    mov ecx, eax
    sub ecx, [edi + LAST_TICK]
    cmp ecx, 64
    jb .Lspace_done
    mov [edi + LAST_TICK], eax
    test esi, esi
    jz .Lno_reflections
    sub esp, 24
    mov eax, [esi]
    mov [esp], eax
    mov [esp + 12], eax
    mov eax, [esi + 8]
    mov [esp + 8], eax
    mov [esp + 20], eax
    movss xmm0, dword ptr [esi + 4]
    mov eax, 0x44bb8000
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
    mov eax, 0x459c4000
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 16], xmm0
    movss xmm0, dword ptr [esp]
    mov eax, 0x42480000
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 12], xmm0
    xor edx, edx
    call surface
    test eax, eax
    jnz .Lcovered
    mov eax, [esp + 4]
    mov [esp + 16], eax
    movss xmm0, dword ptr [esp]
    mov eax, 0x469c4000          # Up to 20 m to a reflector.
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 12], xmm0
    mov edx, 0x80
    call surface
    test eax, eax
    jnz .Lreflector
    mov eax, [esp]
    mov [esp + 12], eax
    movss xmm0, dword ptr [esp + 8]
    mov eax, 0x469c4000
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 20], xmm0
    mov edx, 0x80
    call surface
    test eax, eax
    jnz .Lreflector
    mov eax, [esp + 8]
    mov [esp + 20], eax
    movss xmm0, dword ptr [esp]
    mov eax, 0x469c4000
    movd xmm1, eax
    subss xmm0, xmm1
    movss dword ptr [esp + 12], xmm0
    mov edx, 0x80
    call surface
    test eax, eax
    jnz .Lreflector
    mov eax, [esp]
    mov [esp + 12], eax
    movss xmm0, dword ptr [esp + 8]
    mov eax, 0x469c4000
    movd xmm1, eax
    subss xmm0, xmm1
    movss dword ptr [esp + 20], xmm0
    mov edx, 0x80
    call surface
    test eax, eax
    jnz .Lreflector
    mov eax, 0x3e19999a          # Subtle reflection in an open field.
    jmp .Lsmooth_level
.Lreflector:
    mov eax, 0x3f666666          # Stronger return near a structural surface.
    jmp .Lsmooth_level
.Lcovered:
    mov eax, 0x3e800000
.Lsmooth_level:
    add esp, 24
    jmp .Lset_level
.Lno_reflections:
    xor eax, eax
.Lset_level:
    movd xmm0, eax
    movss xmm1, dword ptr [edi + LEVEL]
    subss xmm0, xmm1
    mov eax, 0x3f0ccccd
    movd xmm2, eax
    mulss xmm0, xmm2
    addss xmm0, xmm1
    movss dword ptr [edi + LEVEL], xmm0
    inc dword ptr [edi + SCENE_UPDATES]
    movd eax, xmm0
    mov ecx, [edi + WET]
    push 0
    push eax
    method ecx, 48
.Lspace_done:
    pop edi
    pop esi
    pop ebx
    ret

surface:
    push esi
    push edi
    lea esi, [esp + 12]
    mov edi, edx
    lea ecx, [ebx + SCENE_MESH]
    lea eax, [esi + 12]
    push 0x00404000
    push edi
    push esi
    push eax
    call_game 0x4071ee
    test eax, eax
    jnz .Lsurface_done
    lea ecx, [ebx + SCENE_MESH]
    lea eax, [esi + 12]
    push 0x00404000
    push edi
    push eax
    push esi
    call_game 0x4071ee
.Lsurface_done:
    pop edi
    pop esi
    ret

.p2align 2
mixer_clsid:
    .long 0x5a508685
    .short 0xa254, 0x4fba
    .byte 0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf
mixer_iid:
    .long 0x8bcf1f58
    .short 0x9fe7, 0x4583
    .byte 0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb
effect_clsid:
    .long 0xa90bc001
    .short 0xe897, 0xe897
    .byte 0x74, 0x39, 0x43, 0x55, 0, 0, 0, 3
effect_module:
    .short 'X','A','P','O','F','X','1','_','5','.','d','l','l',0
effect_factory:
    .asciz "CreateFX"
.p2align 2
echo_parameters:
    .float 1., .08, 72.
wet_send:
    .float .14
