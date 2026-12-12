.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0x94fc78
.equ AUDIO, 0x1785300 - IMAGE
.equ CACHE, 0x1785400 - IMAGE
.equ GEOMETRY_POSITIONS, 0x1785e00 - IMAGE
.equ GET_TICK, 0x1710940 - IMAGE
.equ X3D_INIT, 0x1710c70 - IMAGE
.equ X3D_CALC, 0x1710c74 - IMAGE
.equ PLAYER, 0xc57054 - IMAGE
.equ GAME, 0xc06f3c - IMAGE
.equ SCENE_COLLISION, 0xbf9a7c - IMAGE
.equ RAY_QUERY, 0x4071ee
.equ RAY_EXCLUDE, 0x00404000
.equ AMBIENT_TOKEN, 24
.equ POSITION_TOKEN, 28
.equ REQUEST, 0x123f91c - IMAGE
.equ GAIN_LEFT, 0x123f90f - IMAGE
.equ GAIN_RIGHT, 0x123f910 - IMAGE
.equ ROOM_CODE, 0x9ec1cc - IMAGE

.globl _native_audio
_native_audio:
    .long initial_gain - _native_audio
    .long update_gain - _native_audio
    .long negotiate - _native_audio
    .long spatialize - _native_audio
    .long surround_mode - _native_audio
    .long distance_gain - _native_audio
    .long custom_matrix - _native_audio
    .long apply_matrix - _native_audio
    .long keep_ambient_slot - _native_audio
    .long mark_ambient_slot - _native_audio
    .long refresh_ambient_gain - _native_audio

.macro load_base reg
    call 1f
1:
    pop \reg
    .ifc \reg,ebx
    .byte 0x81, 0xeb
    .else
    .byte 0x81, 0xea
    .endif
    .long BLOCK + (1b - _native_audio) - IMAGE
.endm

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _native_audio) + 4)
.endm

.macro call_game target
    .byte 0xe8
    .long \target - (BLOCK + (. - _native_audio) + 4)
.endm

initial_gain:
    test ecx, ecx
    jz .Lgain_return
    test dword ptr [ebp - 0x14], 0x80000000
    jnz .Lgain_return
    mov eax, [ebp - 0x14]
    xor edx, edx
    jmp process_gain

update_gain:
    mov eax, [ebp - 8]
    mov edx, [ebp - 0x14]
    cmp edx, 1880
    ja .Lgain_return
    add edx, 40                      # Match the engine's 40-byte tracking slots.
process_gain:
    cmp eax, 0x49742400               # Exclude invalid distances and non-finite values.
    ja .Lgain_return
    push ebx
    push esi
    push edi
    push edx
    sub esp, 28
    mov [esp], ecx                   # Position in game coordinates.
    mov [esp + 4], eax
    mov dword ptr [esp + 8], 0x3f800000
    test edx, edx
    cmovz esi, dword ptr [ebp - 0x10]
    movzx esi, byte ptr [esi + 0x15]  # Authored wall transmission percentage.
    mov [esp + 12], esi
    load_base ebx
    inc dword ptr [ebx + AUDIO + 0x08]
    mov [ebx + AUDIO + 0x18], eax
    mov esi, [esp + 28]
    test esi, esi
    jz .Lfirst_sample
    lea esi, [ebx + CACHE + esi - 40]
    mov ecx, [ebp - 0x14]
    mov eax, [ebx + 0xe23a7c]
    mov ecx, [eax + ecx + 0xa0]       # Cue token, not a pointer to the native cue.
    mov [esp + 16], ecx
    call dword ptr [ebx + GET_TICK]
    mov [esp + 20], eax
    mov ecx, [ebx + GAME]
    test ecx, ecx
    jz .Lnew_sample
    movzx ecx, word ptr [ecx + 0x4fac]
    cmp ecx, [esi + 20]
    mov [esi + 20], ecx
    jne .Lnew_sample
    mov ecx, [esp + 16]
    cmp ecx, [esi]
    jne .Lnew_sample
    mov ecx, eax
    sub ecx, [esi + 4]
    cmp ecx, 400
    ja .Lnew_sample
    movss xmm0, dword ptr [esi + 12]
    movss dword ptr [esp + 8], xmm0
    mov [esp + 24], ecx
    sub eax, [esi + 8]
    cmp eax, 16
    jb .Lsmooth_cover
    mov ecx, [esp]
    call refresh_geometry
    test eax, eax
    jz .Lsmooth_cover
    jmp .Ltrace
.Lnew_sample:
    mov ecx, [esp + 16]
    mov [esi], ecx
    mov dword ptr [esp + 24], -1
    mov ecx, [esp]
    mov eax, -1
    call refresh_geometry
    jmp .Ltrace
.Lfirst_sample:
    mov dword ptr [esp + 24], -1
.Ltrace:
    mov eax, 0x43e10000              # A 450-unit near field avoids self-occlusion.
    movd xmm1, eax
    movss xmm0, dword ptr [esp + 4]
    ucomiss xmm0, xmm1
    jbe .Lclear_ray
    mov ecx, [esp]
    test ecx, ecx
    jz .Lclear_ray
    inc dword ptr [ebx + AUDIO + 0x0c]
    push ecx
    call probe_cover
    add esp, 4
    test eax, eax
    jz .Lclear_ray
    inc dword ptr [ebx + AUDIO + 0x10]
    mov edx, eax
    and edx, 7
    mov [ebx + AUDIO + 0x48], edx
    cmp edx, 7
    je .Lsolid_wall
    inc dword ptr [ebx + AUDIO + 0x44]
    mov ecx, 92
    cmp edx, 6
    je .Lcovered_fraction
    test edx, 1
    jz .Lscale_cover
    mov ecx, 88
    cmp edx, 1
    je .Lscale_cover
    mov ecx, 74
    jmp .Lscale_cover
.Lcovered_fraction:
    mov ecx, 88
    jmp .Lscale_cover
.Lsolid_wall:
    inc dword ptr [ebx + AUDIO + 0x40]
    mov ecx, [esp + 12]
    test eax, 8
    jnz .Lexterior_wall
    mov eax, 55
    test ecx, ecx
    cmovz ecx, eax
    mov edx, 42
    cmp ecx, edx
    cmovb ecx, edx
    cmp ecx, eax
    cmova ecx, eax
    jmp .Lscale_cover
.Lexterior_wall:
    mov eax, 48
    test ecx, ecx
    cmovz ecx, eax
    mov edx, 38
    cmp ecx, edx
    cmovb ecx, edx
    cmp ecx, eax
    cmova ecx, eax
.Lscale_cover:
    cvtsi2ss xmm0, ecx
    mov eax, 0x3c23d70a              # 0.01
    movd xmm1, eax
    mulss xmm0, xmm1
    jmp .Lreceived_cover
.Lclear_ray:
    mov dword ptr [ebx + AUDIO + 0x48], 0
    mov eax, 0x3f800000
    movd xmm0, eax
.Lreceived_cover:
    test esi, esi
    jz .Lapply_cover
    mov eax, [esp + 20]
    mov [esi + 8], eax
    movss dword ptr [esi + 16], xmm0
.Lsmooth_cover:
    movss xmm0, dword ptr [esi + 16]
    mov ecx, [esp + 24]
    cmp ecx, -1
    je .Lremember_cover
    cvtsi2ss xmm2, ecx
    movss xmm1, dword ptr [esp + 8]
    mov eax, 0x43610000              # Fade into cover over a 225 ms time constant.
    mov edx, 0x42b40000              # Recover a clear voice faster (90 ms).
    ucomiss xmm0, xmm1
    cmova eax, edx
    movd xmm3, eax
    addss xmm3, xmm2
    divss xmm2, xmm3
    subss xmm0, xmm1
    mulss xmm0, xmm2
    addss xmm0, xmm1
.Lremember_cover:
    movss dword ptr [esi + 12], xmm0
    mov eax, [esp + 20]
    mov [esi + 4], eax
.Lapply_cover:
    movss dword ptr [ebx + AUDIO + 0x1c], xmm0
    movss dword ptr [esp + 8], xmm0
    test word ptr [ebx + REQUEST], 0x400
    jnz .Lauthored_rolloff
    push dword ptr [esp + 4]
    call distance_gain
    add esp, 4
    mulss xmm0, dword ptr [esp + 8]
.Lauthored_rolloff:
    movss dword ptr [ebx + AUDIO + 0x20], xmm0
    mov edx, [esp + 48]
    movzx eax, byte ptr [edi]
    call scale_gain_byte
    mov byte ptr [edi], al
    movzx eax, byte ptr [edx]
    call scale_gain_byte
    mov byte ptr [edx], al
    test esi, esi
    jz .Lgain_finished
    lea ecx, [esi + GEOMETRY_POSITIONS - CACHE]
    movss dword ptr [ecx + 28], xmm0
    mov eax, [esp + 4]
    mov [ecx + 24], eax
    mov al, [edi]
    mov ah, [edx]
    mov [ecx + 32], ax
    mov eax, [esp + 20]
    mov [ecx + 36], eax
.Lgain_finished:
    add esp, 32
    pop edi
    pop esi
    pop ebx
.Lgain_return:
    ret

refresh_geometry:
    lea edx, [ebx + ROOM_CODE]
    add edx, [edx + 24]
    push eax
    call edx
    add esp, 4
    ret

probe_cover:
    # From the listener's head and shoulders toward the world-space source.
    # Return bits for center, left and right. A clear side leaves a path
    # through a doorway instead of flipping every cue to full attenuation.
    push esi
    push edi
    sub esp, 32
    xor edi, edi
    mov edx, [ebx + PLAYER]
    test edx, edx
    jz .Lprobe_done
    mov esi, [esp + 44]
    movss xmm0, dword ptr [edx + 0x94]
    movss xmm1, dword ptr [edx + 0x98]
    movss xmm2, dword ptr [edx + 0x9c]
    movss xmm3, dword ptr [esi]
    movss xmm4, dword ptr [esi + 4]
    movss xmm5, dword ptr [esi + 8]
    # Check both endpoints before calling collision.
    .irp coord,xmm0,xmm1,xmm2,xmm3,xmm4,xmm5
        movd eax, \coord
        and eax, 0x7fffffff
        cmp eax, 0x49742400
        ja .Lprobe_done
    .endr
    mov eax, 0x44bb8000              # 1500 units above the character origin.
    movd xmm6, eax
    addss xmm1, xmm6
    movss dword ptr [esp], xmm0
    movss dword ptr [esp + 4], xmm1
    movss dword ptr [esp + 8], xmm2
    # Shorten at the source by 95 units (up to 10%) so a footstep
    # touching a floor or a prop doesn't count as a barrier.
    subss xmm3, xmm0
    subss xmm4, xmm1
    subss xmm5, xmm2
    movaps xmm6, xmm3
    movaps xmm7, xmm4
    mulss xmm6, xmm6
    mulss xmm7, xmm7
    addss xmm6, xmm7
    movaps xmm7, xmm5
    mulss xmm7, xmm7
    addss xmm6, xmm7
    sqrtss xmm6, xmm6
    mov eax, 0x42be0000
    movd xmm7, eax
    divss xmm7, xmm6
    mov eax, 0x3dcccccd
    movd xmm6, eax
    minss xmm7, xmm6
    mov eax, 0x3f800000
    movd xmm6, eax
    subss xmm6, xmm7
    mulss xmm3, xmm6
    mulss xmm4, xmm6
    mulss xmm5, xmm6
    addss xmm3, xmm0
    addss xmm4, xmm1
    addss xmm5, xmm2
    movss dword ptr [esp + 12], xmm3
    movss dword ptr [esp + 16], xmm4
    movss dword ptr [esp + 20], xmm5
    # Cache the lateral perpendicular before invoking the native query.
    subss xmm3, xmm0
    subss xmm5, xmm2
    movaps xmm6, xmm3
    movaps xmm7, xmm5
    mulss xmm6, xmm6
    mulss xmm7, xmm7
    addss xmm6, xmm7
    sqrtss xmm6, xmm6
    mov eax, 0x43960000              # 300-unit lateral offset.
    movd xmm7, eax
    maxss xmm6, xmm7
    divss xmm7, xmm6
    mulss xmm3, xmm7
    mulss xmm5, xmm7
    movss dword ptr [esp + 24], xmm5
    movss dword ptr [esp + 28], xmm3
    mov eax, esp
    call trace_segment
    mov edi, eax
    mov eax, 0x437a0000              # Side samples differ by 250 units in height.
    movd xmm1, eax
    movss xmm0, dword ptr [esp]
    addss xmm0, [esp + 24]
    movss dword ptr [esp], xmm0
    movss xmm0, dword ptr [esp + 4]
    addss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
    movss xmm0, dword ptr [esp + 8]
    subss xmm0, [esp + 28]
    movss dword ptr [esp + 8], xmm0
    mov eax, esp
    call trace_segment
    lea edi, [edi + eax*2]
    mov eax, 0x43fa0000
    movd xmm1, eax
    movss xmm0, dword ptr [esp]
    subss xmm0, [esp + 24]
    subss xmm0, [esp + 24]
    movss dword ptr [esp], xmm0
    movss xmm0, dword ptr [esp + 4]
    subss xmm0, xmm1
    movss dword ptr [esp + 4], xmm0
    movss xmm0, dword ptr [esp + 8]
    addss xmm0, [esp + 28]
    addss xmm0, [esp + 28]
    movss dword ptr [esp + 8], xmm0
    mov eax, esp
    call trace_segment
    lea edi, [edi + eax*4]
    test edi, edi
    jz .Lprobe_done
    mov eax, [ebx + PLAYER]
    add eax, 0x94
    push esi
    push eax
    call_game 0x9ec1e8
    add esp, 8
    cmp eax, 1
    jne .Ltest_exterior
    inc dword ptr [ebx + AUDIO + 0x58]
    xor edi, edi
    jmp .Lprobe_done
.Ltest_exterior:
    cmp eax, 2
    jne .Lprobe_done
    inc dword ptr [ebx + AUDIO + 0x5c]
    or edi, 8
.Lprobe_done:
    mov eax, edi
    add esp, 32
    pop edi
    pop esi
    ret

trace_segment:
    push esi
    mov esi, eax
    lea ecx, [ebx + SCENE_COLLISION]
    call forward_wall
    test eax, eax
    jnz .Lwall_hit
    # Some native collision faces are directional. Check the opposite
    # direction before treating the segment as open.
    lea ecx, [ebx + SCENE_COLLISION]
    lea edx, [esi + 12]
    push RAY_EXCLUDE
    push 0x80
    push edx
    push esi
    call_game RAY_QUERY
    test eax, eax
    jnz .Lreverse_wall
    jmp .Ltrace_done
.Lreverse_wall:
    inc dword ptr [ebx + AUDIO + 0x4c]
.Lwall_hit:
    inc dword ptr [ebx + AUDIO + 0x3c]
.Lhit:
    mov eax, 1
.Ltrace_done:
    pop esi
    ret

forward_wall:
    lea edx, [esi + 12]
    push RAY_EXCLUDE
    push 0x80
    push esi
    push edx
    call_game RAY_QUERY
    ret

distance_gain:
    # Return gain in xmm0. A 2.2 m near field maintains the authored level.
    mov eax, 0x45098000              # 2200 world units.
    movd xmm1, eax
    movss xmm0, dword ptr [esp + 4]
    subss xmm0, xmm1
    xorps xmm1, xmm1
    maxss xmm0, xmm1
    mov eax, 0x463b8000              # Rolloff scale of 12000 world units.
    movd xmm1, eax
    addss xmm0, xmm1
    divss xmm1, xmm0
    movaps xmm0, xmm1
    ret

scale_gain_byte:
    test eax, eax
    jz .Lscaled
    cmp eax, 127
    ja .Lscaled
    # The engine truncates again after applying the effects bus and ADSR.
    # Leave headroom for these stages, bounded by the incoming level so
    # authored fades, disabled channels and the far end of a curve survive.
    mov ecx, 4
    cmp eax, ecx
    cmovb ecx, eax
    cvtsi2ss xmm1, eax
    mulss xmm1, xmm0
    mov eax, 0x3f000000
    movd xmm2, eax
    addss xmm1, xmm2
    cvttss2si eax, xmm1
    cmp eax, ecx
    cmovb eax, ecx
.Lscaled:
    ret

negotiate:
    load_base edx
    mov eax, [esp + 4]
    mov [edx + AUDIO], eax
    # X3DAudio 1.7 handles the standard masks below. Our matrix covers
    # other bit layouts without passing unsupported masks to the legacy DLL.
    call legacy_mask
    mov [edx + AUDIO + 4], eax
    test eax, eax
    jnz .Linit
    mov dword ptr [esp + 4], 3
.Linit:
    jmp dword ptr [edx + X3D_INIT]

legacy_mask:
    cmp eax, 0x4
    je .Llegacy_yes
    cmp eax, 0x3
    je .Llegacy_yes
    cmp eax, 0xb
    je .Llegacy_yes
    cmp eax, 0x33
    je .Llegacy_yes
    cmp eax, 0x3b
    je .Llegacy_yes
    cmp eax, 0x107
    je .Llegacy_yes
    cmp eax, 0x3f
    je .Llegacy_yes
    cmp eax, 0x60f
    je .Llegacy_yes
    cmp eax, 0xff
    je .Llegacy_yes
    cmp eax, 0x63f
    je .Llegacy_yes
    xor eax, eax
    ret
.Llegacy_yes:
    mov eax, 1
    ret

surround_mode:
    load_base edx
    test dword ptr [edx + AUDIO], 0x730
    jnz .Lmulti
    call_game 0x40cb8a
    ret
.Lmulti:
    mov eax, 2
    ret

spatialize:
    push ebx
    load_base ebx
    mov edx, [esp + 24]              # X3DAUDIO_DSP_SETTINGS.
    lea eax, [ebp - 0x148]
    mov [edx], eax
    mov ecx, [edx + 12]
    mov [ebx + AUDIO + 0x14], ecx
    lea eax, [ecx - 1]
    cmp eax, 17
    ja .Linvalid_matrix
    mov eax, [ebx + AUDIO]
    test eax, eax
    jnz .Lvalidate_mask
    cmp ecx, 2
    je .Lfallback_stereo
    cmp ecx, 1
    jne .Linvalid_matrix
    mov eax, 4
    jmp .Luse_custom_mask
.Lfallback_stereo:
    mov eax, 3
    jmp .Luse_custom_mask
.Lvalidate_mask:
    test eax, 0x7f7
    jz .Linvalid_matrix
    test eax, 0xfffc0000
    jnz .Linvalid_matrix
    mov edx, eax
    and eax, 0x55555555
    shr edx, 1
    and edx, 0x55555555
    add eax, edx
    mov edx, eax
    and eax, 0x33333333
    shr edx, 2
    and edx, 0x33333333
    add eax, edx
    mov edx, eax
    shr edx, 4
    add eax, edx
    and eax, 0x0f0f0f0f
    imul eax, eax, 0x01010101
    shr eax, 24
    cmp eax, ecx
    jne .Linvalid_matrix
    cmp dword ptr [ebx + AUDIO + 4], 0
    je .Lcustom
    inc dword ptr [ebx + AUDIO + 0x24]
    pop ebx
    load_base edx
    jmp dword ptr [edx + X3D_CALC]
.Lcustom:
    mov eax, [ebx + AUDIO]
.Luse_custom_mask:
    inc dword ptr [ebx + AUDIO + 0x28]
    mov ebx, [esp + 16]              # Emitter.
    mov edx, [esp + 24]
    push dword ptr [edx]
    push dword ptr [ebx + 0x24]       # Relative Z.
    push dword ptr [ebx + 0x1c]       # Relative X.
    push ecx
    push eax
    call custom_matrix
    add esp, 20
    pop ebx
    ret
.Linvalid_matrix:
    # Returning zero destinations makes the preceding caller skip SetMatrix.
    mov edx, [esp + 24]
    mov dword ptr [edx + 12], 0
    pop ebx
    ret

custom_matrix:
    # For uncommon layouts, project the emitter to its two closest full-range
    # speakers in Windows bit order. A subwoofer never gets an unfiltered copy.
    push ebx
    push esi
    push edi
    push ebp
    sub esp, 16
    mov ebx, [esp + 36]              # Mask.
    mov ecx, [esp + 40]              # Destination count.
    movss xmm0, dword ptr [esp + 44]
    movss xmm1, dword ptr [esp + 48]
    mov edi, [esp + 52]              # Matrix.
    xor eax, eax
    mov esi, edi
.Lclear_matrix:
    mov [esi], eax
    add esi, 4
    dec ecx
    jnz .Lclear_matrix
    call .Ltable_address
.Ltable_address:
    pop esi
    .byte 0x81, 0xc6
    .long speaker_angles - .Ltable_address
    mov dword ptr [esp], -1
    mov dword ptr [esp + 4], -1
    mov eax, 0xc0000000
    movd xmm2, eax
    movaps xmm3, xmm2
    xor ebp, ebp
    xor edx, edx
.Lspeaker_loop:
    test bl, 1
    jz .Lnext_speaker
    cmp ebp, 3
    je .Ladvance_output
    cmp ebp, 11                     # Keep elevation speakers available to the system.
    jae .Ladvance_output
    movss xmm4, dword ptr [esi]
    movss xmm5, dword ptr [esi + 4]
    movaps xmm6, xmm4
    movaps xmm7, xmm5
    mulss xmm4, xmm0
    mulss xmm5, xmm1
    addss xmm4, xmm5
    mulss xmm6, xmm1
    mulss xmm7, xmm0
    subss xmm6, xmm7
    xorps xmm7, xmm7
    ucomiss xmm6, xmm7
    jb .Lleft_speaker
    ucomiss xmm4, xmm2
    jbe .Ladvance_output
    mov [esp], edx
    movaps xmm2, xmm4
    jmp .Ladvance_output
.Lleft_speaker:
    ucomiss xmm4, xmm3
    jbe .Ladvance_output
    mov [esp + 4], edx
    movaps xmm3, xmm4
.Ladvance_output:
    inc edx
    cmp edx, [esp + 40]
    jae .Lweights
.Lnext_speaker:
    shr ebx, 1
    cmp ebp, 11
    jae .Ladvance_bit
    add esi, 8
.Ladvance_bit:
    inc ebp
    cmp ebp, 18
    jb .Lspeaker_loop
.Lweights:
    mov eax, [esp]
    cmp eax, -1
    jne .Lright_found
    mov eax, [esp + 4]
    cmp eax, -1
    je .Lsafe_front
    jmp .Lsingle
.Lright_found:
    mov edx, [esp + 4]
    cmp edx, -1
    je .Lsingle
    # Chord distances on the unit circle. Equal-power weights maintain level.
    mov ecx, 0x3f800000
    movd xmm4, ecx
    movaps xmm5, xmm4
    subss xmm4, xmm2
    subss xmm5, xmm3
    xorps xmm2, xmm2
    maxss xmm4, xmm2
    maxss xmm5, xmm2
    sqrtss xmm4, xmm4
    sqrtss xmm5, xmm5
    movaps xmm2, xmm4
    addss xmm2, xmm5
    xorps xmm3, xmm3
    ucomiss xmm2, xmm3
    jbe .Lsingle
    divss xmm5, xmm2
    divss xmm4, xmm2
    sqrtss xmm5, xmm5
    sqrtss xmm4, xmm4
    movss dword ptr [edi + 4*eax], xmm5
    movss dword ptr [edi + 4*edx], xmm4
    jmp .Lmatrix_done
.Lsafe_front:
    xor eax, eax
    test dword ptr [esp + 36], 0x7f7
    jz .Lmatrix_done
.Lsingle:
    mov dword ptr [edi + 4*eax], 0x3f800000
.Lmatrix_done:
    add esp, 16
    pop ebp
    pop edi
    pop esi
    pop ebx
    ret

apply_matrix:
    test edx, edx
    jz .Lskip_matrix
    push ecx
    push edx
    push dword ptr [ebp - 0xf8]
    push edi
    call_game 0x69a2a0
    load_base edx
    mov [edx + AUDIO + 0x2c], eax     # XACT HRESULT.
    test eax, eax
    js .Lrejected_matrix
    inc dword ptr [edx + AUDIO + 0x30]
    jump_game 0x97aaf7
.Lrejected_matrix:
    inc dword ptr [edx + AUDIO + 0x34]
.Lskip_matrix:
    jump_game 0x97aaf7

keep_ambient_slot:
    # ESE is the room's physical environment-sound controller. Preserve
    # both original call-site policies for ordinary and explicitly 2D sounds.
    push ebx
    load_base ebx
    call ambient_origin
    pop ebx
    test eax, eax
    jnz .Lallocate
    cmp byte ptr [ebp - 4], 0
    jne .Lallocate
    cmp byte ptr [ebp - 1], 0
    je .Lnot_needed
.Lallocate:
    jump_game 0x96e761
.Lnot_needed:
    jump_game 0x96e7fd

ambient_origin:
    xor eax, eax
    cmp dword ptr [ebp + 0x10], 0
    je .Lambient_origin_done
    mov eax, [ebp + 4]
    sub eax, ebx
    cmp eax, 0x6c7175 - IMAGE        # Scheduled room emitter.
    je .Lambient_origin_yes
    cmp eax, 0x6c7328 - IMAGE        # Triggered room emitter with coordinates.
    sete al
    movzx eax, al
.Lambient_origin_done:
    ret
.Lambient_origin_yes:
    mov eax, 1
    ret

mark_ambient_slot:
    # ECX holds the selected slot index until the next stock instruction.
    push eax
    push ebx
    load_base ebx
    call ambient_origin
    imul edx, ecx, 40
    test eax, eax
    jz .Lwrite_ambient_mark
    mov eax, edi                    # Existing opaque handle, never a raw cue pointer.
    inc dword ptr [ebx + AUDIO + 0x50]
.Lwrite_ambient_mark:
    mov [ebx + CACHE + edx + AMBIENT_TOKEN], eax
    test eax, eax
    jnz .Lwrite_position_mark
    xor eax, eax
    test word ptr [ebx + REQUEST], 0x18
    jz .Lwrite_position_mark
    cmp dword ptr [ebp + 0x10], 0
    cmovne eax, edi
.Lwrite_position_mark:
    mov [ebx + CACHE + edx + POSITION_TOKEN], eax
    pop ebx
    pop eax
    mov cl, byte ptr [ebp - 5]
    movzx edx, byte ptr [ebp - 6]
    jump_game 0x96e78e

refresh_ambient_gain:
    # Pan-only entries never initialize the global gain bytes. Use each
    # positional cue's own levels and never inherit the preceding cue's gain.
    load_base edx
    test word ptr [edx + REQUEST], 0x18
    jnz .Lresume_native_gain
    mov eax, [ebp - 0x14]
    cmp eax, 1880
    ja .Lsubmit_without_gain
    mov ecx, [edx + CACHE + eax + POSITION_TOKEN]
    test ecx, ecx
    jz .Lsubmit_without_gain
    cmp ecx, [ebx + 0x10]
    jne .Lsubmit_without_gain
    cmp ecx, [edx + CACHE + eax + AMBIENT_TOKEN]
    je .Lambient_refresh
    inc dword ptr [edx + AUDIO + 0x74]
    jmp .Lrefresh_base_levels
.Lambient_refresh:
    inc dword ptr [edx + AUDIO + 0x54]
.Lrefresh_base_levels:
    push ebx
    push esi
    push edi
    mov esi, ebx
    mov ebx, edx
    movzx ecx, word ptr [esi + 0xe]
    movzx edx, word ptr [esi + 0xc]
    push ecx
    push edx
    call_game 0x4098d1
    add esp, 8
    mov [ebx + GAIN_LEFT], al
    movzx ecx, word ptr [esi + 0xe]
    movzx edx, word ptr [esi + 0xc]
    push ecx
    push edx
    call_game 0x40236f
    add esp, 8
    mov [ebx + GAIN_RIGHT], al
    lea ecx, [esi + 0x14]
    lea edi, [ebx + GAIN_LEFT]
    lea edx, [ebx + GAIN_RIGHT]
    mov esi, [ebp - 0x10]
    push edx
    call update_gain
    add esp, 4
    or word ptr [ebx + REQUEST], 0x18
    pop edi
    pop esi
    pop ebx
.Lresume_native_gain:
    load_base edx
    cmp byte ptr [edx + GAIN_LEFT], 0
    jump_game 0x970905
.Lsubmit_without_gain:
    inc dword ptr [edx + AUDIO + 0x70]
    cmp word ptr [edx + REQUEST], 0
    je .Lno_changes_to_submit
    jump_game 0x970910
.Lno_changes_to_submit:
    jump_game 0x970936

.p2align 2
speaker_angles:
    .float -0.500000,  0.866025      # FL
    .float  0.500000,  0.866025      # FR
    .float  0.000000,  1.000000      # FC
    .float  0.000000,  0.000000      # LFE
    .float -0.707107, -0.707107      # BL
    .float  0.707107, -0.707107      # BR
    .float -0.258819,  0.965926      # FLC
    .float  0.258819,  0.965926      # FRC
    .float  0.000000, -1.000000      # BC
    .float -1.000000,  0.000000      # SL
    .float  1.000000,  0.000000      # SR
