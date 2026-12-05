.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0x9ec1cc
.equ SCENE_COLLISION, 0xbf9a7c - IMAGE
.equ PLAYER, 0xc57054 - IMAGE
.equ AUDIO, 0x1785300 - IMAGE
.equ CACHE, 0x1785400 - IMAGE
.equ GAME, 0xc06f3c - IMAGE
.equ GEOMETRY_POSITIONS, 0x1785e00 - IMAGE
.equ POSITION_TOKEN, 28
.equ POSITIONAL_CODE, 0x94fc78 - IMAGE

.globl _room_acoustics
_room_acoustics:
    .long shared_space - _room_acoustics
    .long initial_region_gain - _room_acoustics
    .long update_region_gain - _room_acoustics
    .long refresh_region_gain - _room_acoustics
    .long initial_boundary_gain - _room_acoustics
    .long update_boundary_gain - _room_acoustics
    .long refresh_cover_geometry - _room_acoustics

.macro game_call target
    .byte 0xe8
    .long \target - (BLOCK + (. - _room_acoustics) + 4)
.endm

.macro game_jump target
    .byte 0xe9
    .long \target - (BLOCK + (. - _room_acoustics) + 4)
.endm

.macro load_base
    call 1f
1:
    pop ebx
    .byte 0x81, 0xeb
    .long BLOCK + (1b - _room_acoustics) - IMAGE
.endm

shared_space:
    # Returns 1 for shared cover with a clear head-height path, 2 for a
    # roofed listener and an exposed source, or 0 when ordinary tracing applies.
    push ebx
    push esi
    push edi
    sub esp, 24
    load_base
    mov esi, [esp + 40]             # Player origin.
    mov edi, [esp + 44]             # Emitter origin.
    mov eax, [esi]
    mov [esp], eax
    mov eax, [esi + 8]
    mov [esp + 8], eax
    movss xmm0, dword ptr [esi + 4]
    mov eax, 0x44bb8000            # Head height.
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
    mov eax, esp
    call roof_above
    test eax, eax
    jz .Lspace_done
    mov eax, [edi]
    mov [esp], eax
    mov eax, [edi + 8]
    mov [esp + 8], eax
    movss xmm0, dword ptr [edi + 4]
    mov eax, 0x43340000            # Lift surface emitters off their support.
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
    mov eax, esp
    call roof_above
    push eax                       # A clear upper path takes precedence over roof detection.
    mov eax, [esi]
    mov [esp + 16], eax
    mov eax, [esi + 8]
    mov [esp + 24], eax
    movss xmm0, dword ptr [esi + 4]
    mov eax, 0x44fa0000            # Clear low fixtures near the listener.
    movd xmm1, eax
    addss xmm0, xmm1
    movss dword ptr [esp + 20], xmm0
    movss xmm2, dword ptr [edi + 4]
    mov eax, 0x43af0000            # Emitter minimum: 350 units above its origin.
    movd xmm1, eax
    addss xmm1, xmm2
    maxss xmm0, xmm1
    mov eax, 0x44fa0000            # Emitter maximum: 2000 units above its origin.
    movd xmm1, eax
    addss xmm1, xmm2
    minss xmm0, xmm1
    movss dword ptr [esp + 8], xmm0
    lea eax, [esp + 4]
    mov edx, 0x80                  # Head-height wall check.
    call structural_segment
    pop ecx
    test eax, eax
    jnz .Lupper_blocked
    mov eax, 1
    jmp .Lspace_done
.Lupper_blocked:
    xor eax, eax
    test ecx, ecx
    setz al
    add eax, eax
.Lspace_done:
    add esp, 24
    pop edi
    pop esi
    pop ebx
    ret

roof_above:
    # The second point is slightly offset in X to avoid a degenerate
    # horizontal projection in the engine's broadphase.
    movss xmm0, dword ptr [eax]
    mov ecx, 0x42480000
    movd xmm1, ecx
    addss xmm0, xmm1
    movss dword ptr [eax + 12], xmm0
    movss xmm0, dword ptr [eax + 4]
    mov ecx, 0x459c4000            # Search up to 5000 world units.
    movd xmm1, ecx
    addss xmm0, xmm1
    movss dword ptr [eax + 16], xmm0
    mov ecx, [eax + 8]
    mov [eax + 20], ecx
    xor edx, edx                   # Include ceilings and other structural faces.
    jmp structural_segment

structural_segment:
    push esi
    push edi
    mov esi, eax
    mov edi, edx
    lea ecx, [ebx + SCENE_COLLISION]
    lea eax, [esi + 12]
    push 0x00404000
    push edi
    push esi
    push eax
    game_call 0x4071ee
    test eax, eax
    jnz .Lstructural_done
    lea ecx, [ebx + SCENE_COLLISION]
    lea eax, [esi + 12]
    push 0x00404000
    push edi
    push eax
    push esi
    game_call 0x4071ee
.Lstructural_done:
    pop edi
    pop esi
    ret

initial_region_gain:
    mov ecx, [ebp + 0x10]
    jmp region_gain
update_region_gain:
    call tracked_position
    jz .Llegacy_region
    lea ecx, [ebx + 0x14]
region_gain:
    push ebx
    load_base
    call gameplay_source
    jz .Llegacy_region_pop
    cmp byte ptr [edi + 0xe], 0
    je .Lregion_done
    inc dword ptr [ebx + AUDIO + 0x68]
.Lregion_done:
    pop ebx
    ret
.Llegacy_region_pop:
    pop ebx
.Llegacy_region:
    game_jump 0x96bd50

initial_boundary_gain:
    jmp boundary_gain
update_boundary_gain:
    call tracked_position
    jz .Llegacy_boundary
boundary_gain:
    # The stock FSE inclusion volume writes a level of 1 to both channels
    # regardless of physical walls, distance or doorway position.
    mov ecx, esi
    push ebx
    load_base
    call gameplay_source
    jz .Llegacy_boundary_pop
    test byte ptr [eax + 0x14], 0x20
    jz .Lboundary_done
    inc dword ptr [ebx + AUDIO + 0x64]
.Lboundary_done:
    pop ebx
    ret
.Llegacy_boundary_pop:
    pop ebx
.Llegacy_boundary:
    game_jump 0x96bce0

gameplay_source:
    # Keep authored triggers for scripted cameras, menus and non-world cues.
    test ecx, ecx
    jz .Lsource_done
    push eax
    mov eax, [ebx + GAME]
    test eax, eax
    jz .Lnot_gameplay_source
    cmp byte ptr [eax + 0x20], 3
    jne .Lnot_gameplay_source
    test dword ptr [eax + 0x501c], 0x14101000
    jnz .Lnot_gameplay_source
    cmp dword ptr [ebx + PLAYER], 0
    je .Lnot_gameplay_source
    .irp component,0,4,8
        mov eax, [ecx + \component]
        and eax, 0x7fffffff
        cmp eax, 0x49742400
        ja .Lnot_gameplay_source
    .endr
    or ecx, ecx
    pop eax
.Lsource_done:
    ret
.Lnot_gameplay_source:
    xor ecx, ecx
    pop eax
    ret

refresh_cover_geometry:
    # EAX is the elapsed time since the last trace, or -1 on slot reset.
    # Reuse the previous rays for stationary sources. On movement, allow
    # an early refresh after 16 ms without tracing on every rendered frame.
    cmp eax, 16
    jb .Lgeometry_cached
    lea edx, [esi + GEOMETRY_POSITIONS - CACHE]
    mov eax, [ebx + PLAYER]
    test eax, eax
    jz .Lgeometry_trace
    add eax, 0x94
    test ecx, ecx
    jz .Lgeometry_trace
    movq xmm0, [eax]
    movss xmm2, dword ptr [eax + 8]
    movlhps xmm0, xmm2
    movq xmm1, [ecx]
    movss xmm2, dword ptr [ecx + 8]
    movlhps xmm1, xmm2
    # A 3D squared-distance threshold catches lateral movement even when
    # the range between the same two points is unchanged.
    cmp dword ptr [esp + 4], 32
    jae .Lremember_geometry
    movq xmm2, [edx]
    movss xmm4, dword ptr [edx + 8]
    movlhps xmm2, xmm4
    movq xmm3, [edx + 12]
    movss xmm4, dword ptr [edx + 20]
    movlhps xmm3, xmm4
    subps xmm2, xmm0
    subps xmm3, xmm1
    mulps xmm2, xmm2
    mulps xmm3, xmm3
    movaps xmm4, xmm2
    shufps xmm4, xmm4, 0x55
    addss xmm4, xmm2
    shufps xmm2, xmm2, 0xaa
    addss xmm4, xmm2
    movaps xmm2, xmm3
    shufps xmm2, xmm2, 0x55
    addss xmm2, xmm3
    shufps xmm3, xmm3, 0xaa
    addss xmm2, xmm3
    maxss xmm4, xmm2
    mov eax, 0x47610000            # 240 world units squared.
    movd xmm2, eax
    ucomiss xmm4, xmm2
    jb .Lgeometry_cached
    inc dword ptr [ebx + AUDIO + 0x6c]
.Lremember_geometry:
    movq [edx], xmm0
    shufps xmm0, xmm0, 0xaa
    movss [edx + 8], xmm0
    movq [edx + 12], xmm1
    shufps xmm1, xmm1, 0xaa
    movss [edx + 20], xmm1
.Lgeometry_trace:
    mov eax, 1
    ret
.Lgeometry_cached:
    xor eax, eax
    ret

tracked_position:
    push eax
    push edx
    push ebx
    mov eax, [ebp - 0x14]
    cmp eax, 1880
    ja .Lno_position
    mov edx, [ebx + 0x10]
    test edx, edx
    jz .Lno_position
    load_base
    cmp [ebx + CACHE + eax + POSITION_TOKEN], edx
    sete al
    test al, al
    jmp .Lposition_done
.Lno_position:
    xor eax, eax
.Lposition_done:
    pop ebx
    pop edx
    pop eax
    ret

refresh_region_gain:
    # Slot mode 8 starts with raw authored levels and previously only used
    # the listener's FSE region. Keep the non-positional branch stock.
    call tracked_position
    jz .Llegacy_region
    push eax
    push dword ptr [esp + 8]
    call update_region_gain
    add esp, 4
    pop eax
    push esi
    push edi
    push dword ptr [esp + 12]
    mov esi, edi
    mov edi, eax
    push ebx
    load_base
    lea edx, [ebx + POSITIONAL_CODE]
    add edx, [edx + 4]
    inc dword ptr [ebx + AUDIO + 0x60]
    pop ebx
    lea ecx, [ebx + 0x14]
    call edx
    add esp, 4
    pop edi
    pop esi
    ret
