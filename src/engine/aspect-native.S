.intel_syntax noprefix
.text
.equ IMAGE, 0x400000
.equ BLOCK, 0x6a4960
.equ MODEL, 0x6a4d00 - IMAGE
.equ STATE, 0x1786600 - IMAGE
.equ SCREEN_WIDTH, 0x10ed72c - IMAGE
.equ SCREEN_HEIGHT, 0x10ed728 - IMAGE
.equ GLOBAL, 0xc06f3c - IMAGE
.equ STATUS, 0x501c
.equ CINESCO_CLASS, 0x30
.equ MOVIE_STATUS, 0x14000000
.equ SCRIPTED_SCENE, 0x08101000
.equ AUTHORED_SEQUENCE, MOVIE_STATUS | SCRIPTED_SCENE
.equ SUBSCREEN, 0x00040000
.equ WIDTH, 0
.equ FIT_Y, 16
.equ CAMERA_ASPECT, 20
.equ WORLD_WIDTH, 24
.equ UI_WIDTH, 32
.equ EFFECT_ASPECT, 40
.equ UI_PROJECTIONS, 52
.equ MEDIA_PROJECTIONS, 56
.equ FOCAL_SCALE, 60
.equ PERSPECTIVE_CALLS, 64
.equ FRUSTUM_CALLS, 68
.equ HUD_PROJECTIONS, 72
.equ APERTURE_SKIPS, 76
.equ HUD_BOTTOM, 88
.equ SCENE_APERTURE_SKIPS, 92

.globl _native_aspect
_native_aspect:
    .long presentation - _native_aspect
    .long camera_aspect - _native_aspect
    .long multiply_world_width - _native_aspect
    .long divide_world_width - _native_aspect
    .long divide_ui_width - _native_aspect
    .long multiply_effect_aspect - _native_aspect
    .long ui_projection - _native_aspect
    .long media_projection - _native_aspect
    .long movie_background - _native_aspect
    .long perspective_focal - _native_aspect
    .long frustum_tangent - _native_aspect
    .long refresh_frustum - _native_aspect
    .long hud_projection - _native_aspect
    .long scene_aperture - _native_aspect
    .long backdrop - _native_aspect
    .long action_label_y - _native_aspect

.macro load_base reg, modrm
    call 1f
1:
    pop \reg
    .byte 0x81, \modrm
    .long BLOCK + (1b - _native_aspect) - IMAGE
.endm

.macro game_jump location
    .byte 0xe9
    .long \location - (BLOCK + (. - _native_aspect) + 4)
.endm

.macro reference_addr
    .byte 0x8d, 0x82
    .long BLOCK + (aspect_reference - _native_aspect) - IMAGE
.endm

presentation:
    # In the presentation setup, EAX and ECX are the selected backbuffer
    # dimensions. The two original copies stay synchronized.
    pushfd
    push eax
    push ecx
    push edx
    load_base edx, 0xea
    mov [edx + SCREEN_WIDTH], eax
    mov [edx + SCREEN_HEIGHT], ecx
    reference_addr
    push eax
    lea eax, [edx + STATE]
    push eax
    push ecx
    push dword ptr [esp + 20]
    lea eax, [edx + MODEL]
    add eax, [eax]
    call eax
    add esp, 16
    pop edx
    pop ecx
    pop eax
    popfd
    ret

.macro dynamic_operand name, instruction, width, field, native
\name:
    # The replaced x87 instructions keep EFLAGS and the live GPRs.
    pushfd
    push eax
    load_base eax, 0xe8
    cmp dword ptr [eax + STATE + WIDTH], 0
    jz 1f
    \instruction \width ptr [eax + STATE + \field]
    jmp 2f
1:
    \instruction \width ptr [eax + \native - IMAGE]
2:
    pop eax
    popfd
    ret
.endm

dynamic_operand camera_aspect, fld, dword, CAMERA_ASPECT, 0xb1377c
dynamic_operand multiply_world_width, fmul, qword, WORLD_WIDTH, 0xb20678
dynamic_operand divide_world_width, fdiv, qword, WORLD_WIDTH, 0xb20678
dynamic_operand divide_ui_width, fdiv, qword, UI_WIDTH, 0xb20678
dynamic_operand multiply_effect_aspect, fmul, qword, EFFECT_ASPECT, 0xb18088

ui_projection:
    load_base edx, 0xea
    inc dword ptr [edx + STATE + UI_PROJECTIONS]
    jmp fit_projection
media_projection:
    load_base edx, 0xea
    inc dword ptr [edx + STATE + MEDIA_PROJECTIONS]
fit_projection:
    # cdecl C_MTXOrtho(matrix, top, bottom, left, right, near, far).
    reference_addr
    push eax
    lea eax, [edx + STATE]
    push eax
    lea eax, [esp + 16]
    push eax
    lea eax, [edx + MODEL]
    add eax, [eax + 4]
    call eax
    add esp, 12
    game_jump 0x40c2b1

movie_background:
    # Sofdec may leave areas of the backbuffer uncovered. Select the
    # engine's explicit background color while either movie flag is set.
    test dword ptr [edx + STATUS], MOVIE_STATUS
    jnz .Lmovie_color
    test byte ptr [edx + 0x5020], 0x40
.Lmovie_color:
    ret

.macro camera_scale aspect_arg, field, counter, screen=0
    pushfd
    push edx
    load_base edx, 0xea
    cmp dword ptr [edx + STATE + WIDTH], 0
    jz 1f
    push eax
    .if \screen
    # Four audited callers project onto square intermediate targets.
    # Their aspect happens to equal the world camera on a 4:3 display.
    mov eax, [ebp + 4]
    sub eax, edx
    cmp eax, 0x6ca4de - IMAGE
    je 3f
    cmp eax, 0x6c7b38 - IMAGE
    je 3f
    cmp eax, 0x6c8011 - IMAGE
    je 3f
    cmp eax, 0x6c8361 - IMAGE
    je 3f
    .endif
    mov eax, dword ptr [ebp + \aspect_arg]
    cmp eax, [edx + STATE + CAMERA_ASPECT]
    pop eax
    jne 1f
    fmul dword ptr [edx + STATE + \field]
    inc dword ptr [edx + STATE + \counter]
    jmp 1f
    .if \screen
3:
    pop eax
    .endif
1:
    pop edx
    popfd
.endm

perspective_focal:
    camera_scale 0x10, FOCAL_SCALE, PERSPECTIVE_CALLS, 1
    fstp dword ptr [ebp + 0xc]
    fld dword ptr [ebp + 0xc]
    ret

frustum_tangent:
    camera_scale 0xc, FIT_Y, FRUSTUM_CALLS
    lea edi, [ebx + 0x48]
    lea eax, [ebx + 0x54]
    ret

refresh_frustum:
    # Keep the engine's FOV and clip-plane comparison, and include its stored
    # aspect so a D3D reset also rebuilds the visibility frustum.
    fucompp
    fnstsw ax
    test ah, 0x44
    jp 2f
    push edx
    pushfd
    load_base edx, 0xea
    cmp dword ptr [edx + STATE + WIDTH], 0
    je 1f
    mov edx, [edx + STATE + CAMERA_ASPECT]
    cmp edx, [esi + 0x8]
    je 1f
    add esp, 4
    xor edx, edx
    pop edx
    ret
1:
    popfd
    pop edx
2:
    ret

hud_projection:
    # ID sprites use the already fitted camera matrix in the HUD draw path.
    # Keep that matrix shared with the world and count its use in gameplay.
    load_base edx, 0xea
    inc dword ptr [edx + STATE + HUD_PROJECTIONS]
    game_jump 0x40e395

scene_aperture:
    # IDC_CINESCO covers the edges of the already rendered 3D scene.
    mov eax, [esp + 4]
    cmp byte ptr [eax + 2], CINESCO_CLASS
    jne .Ldraw_original_overlay
    load_base edx, 0xea
    cmp dword ptr [edx + STATE + WIDTH], 0
    je .Ldraw_original_overlay
    mov eax, [edx + GLOBAL]
    test eax, eax
    jz .Ldraw_original_overlay
    test dword ptr [eax + STATUS], MOVIE_STATUS
    jnz .Ldraw_original_overlay
    test dword ptr [eax + STATUS], SCRIPTED_SCENE
    jz 1f
    inc dword ptr [edx + STATE + SCENE_APERTURE_SKIPS]
    ret 4
1:
    inc dword ptr [edx + STATE + APERTURE_SKIPS]
    ret 4
.Ldraw_original_overlay:
    game_jump 0x405579

backdrop:
    # Keep the native renderer's blend and texture mode dispatch for every draw.
    load_base edx, 0xea
    call gameplay_hud
    push eax
    lea eax, [edx + 0x644f10 - IMAGE]
    push eax
    reference_addr
    push eax
    lea eax, [edx + STATE]
    push eax
    push dword ptr [esp + 20]
    lea eax, [edx + MODEL]
    add eax, [eax + 8]
    call eax
    add esp, 20
    ret

action_label_y:
    # Action messages use their own font renderer and the same original anchor.
    fld dword ptr [esi + 0x98]
    pushfd
    push eax
    push edx
    load_base edx, 0xea
    call gameplay_hud
    test eax, eax
    jz 1f
    fsub dword ptr [edx + STATE + HUD_BOTTOM]
1:
    pop edx
    pop eax
    popfd
    ret

gameplay_hud:
    mov eax, [edx + GLOBAL]
    test eax, eax
    jz 1f
    test dword ptr [eax + STATUS], AUTHORED_SEQUENCE | SUBSCREEN
    setz al
    movzx eax, al
1:
    ret

.p2align 3
aspect_reference:
    .double 1280.0, 720.0, 0.75, -0.5
    .float 1.0, 0.5
