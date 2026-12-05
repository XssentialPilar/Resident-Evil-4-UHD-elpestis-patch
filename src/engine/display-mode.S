
.intel_syntax noprefix
.text
.equ BLOCK, 0x96a8a0
.equ IMAGE, 0x400000
.equ CACHE, 0x1785100 - IMAGE
.equ BUFFER_STATS, 0x1785160 - IMAGE
.equ WINDOW, 0x10ecb30 - IMAGE
.equ DEVICE, 0x10ecb28 - IMAGE
.equ WINDOWED, 0x10bdd20 - IMAGE
.equ PP_REFRESH, 0x10bdd30 - IMAGE
.equ GET_TICK, 0x1710940 - IMAGE
.equ MODULE_HANDLE, 0x1710898 - IMAGE
.equ PROC_ADDRESS, 0x17109f4 - IMAGE

.globl _native_display
_native_display:
    .long display_label - _native_display
    .long desktop_profile - _native_display
    .long compare_mode - _native_display
    .long grow_vertex - _native_display
    .long grow_index - _native_display

.macro jump_game target
    .byte 0xe9
    .long \target - (BLOCK + (. - _native_display) + 4)
.endm
.macro call_game target
    .byte 0xe8
    .long \target - (BLOCK + (. - _native_display) + 4)
.endm
.macro load_base reg
    call 1f
1:
    pop \reg
    .ifc \reg,ebx
    .byte 0x81, 0xeb
    .else
    .byte 0x81, 0xea
    .endif
    .long BLOCK + (1b - _native_display) - IMAGE
.endm

display_label:
    mov ecx, [ebp - 0x10c]
    test ecx, ecx
    jnz fixed_label
    call current_hz
    mov ecx, eax
    load_base edx
    mov eax, [edx + 0xc06f3c - IMAGE]
    test eax, eax
    je english_label
    movzx eax, byte ptr [eax + 0x4fa3]
    cmp eax, 8
    jbe known_label
english_label:
    mov eax, 2
known_label:
    .byte 0x81, 0xc2
    .long BLOCK + locale_table - _native_display - IMAGE
    test ecx, ecx
    jz use_auto
    mov eax, [edx + eax*8]
    jmp render_label
use_auto:
    mov eax, [edx + eax*8 + 4]
render_label:
    add eax, edx
    push 0
    push 0
    push ecx
    push eax
    .byte 0x81, 0xc2
    .long 0xc7a130 - BLOCK - (locale_table - _native_display)
    push edx
    call_game 0x402db5
    jump_game 0x7450d6
fixed_label:
    jump_game 0x7450b8

# EAX returns the configured output refresh rate. Query every 250 ms
# while the settings page is rendered, or immediately after a device reset.
current_hz:
    push ebx
    push esi
    push edi
    load_base ebx
    lea esi, [ebx + CACHE]
    call dword ptr [ebx + GET_TICK]
    mov edx, eax
    sub edx, [esi]
    cmp edx, 250
    jae refresh_now
    mov edx, [ebx + WINDOW]
    cmp edx, [esi + 4]
    jne refresh_now
    mov edx, [ebx + DEVICE]
    cmp edx, [esi + 8]
    jne refresh_now
    mov edx, [ebx + WINDOWED]
    cmp edx, [esi + 12]
    jne refresh_now
    mov edx, [ebx + PP_REFRESH]
    cmp edx, [esi + 16]
    je use_cache
refresh_now:
    mov [esi], eax
    mov eax, [ebx + WINDOW]
    mov [esi + 4], eax
    mov eax, [ebx + DEVICE]
    mov [esi + 8], eax
    mov eax, [ebx + WINDOWED]
    mov [esi + 12], eax
    mov eax, [ebx + PP_REFRESH]
    mov [esi + 16], eax
    mov dword ptr [esi + 24], 0
    cmp dword ptr [esi + 12], 0
    jne window_mode
    call device_hz
    cmp eax, 1
    ja save_device_hz
    call monitor_hz
    cmp eax, 1
    ja save_monitor_hz
    mov eax, [esi + 16]
    cmp eax, 1
    jbe no_valid_hz
    mov dword ptr [esi + 24], 3
    jmp save_hz
window_mode:
    call monitor_hz
    cmp eax, 1
    ja save_monitor_hz
    call device_hz
    cmp eax, 1
    jbe no_valid_hz
save_device_hz:
    mov dword ptr [esi + 24], 1
    jmp save_hz
save_monitor_hz:
    mov dword ptr [esi + 24], 2
    jmp save_hz
no_valid_hz:
    xor eax, eax
save_hz:
    mov [esi + 20], eax
use_cache:
    mov eax, [esi + 20]
    pop edi
    pop esi
    pop ebx
    ret

device_hz:
    mov edx, [esi + 8]
    xor eax, eax
    test edx, edx
    jz device_hz_end
    sub esp, 16
    mov eax, esp
    push eax
    push 0
    push edx
    mov ecx, [edx]
    call dword ptr [ecx + 0x20]
    test eax, eax
    js lost_device
    mov eax, [esp + 8]
    add esp, 16
    ret
lost_device:
    add esp, 16
    xor eax, eax
device_hz_end:
    ret

# In a window, Windows locates the monitor that actually contains the game.
# Resolve USER32 exports once and retain Direct3D as the fallback.
monitor_hz:
    cmp dword ptr [esi + 4], 0
    je unavailable_monitor
    cmp dword ptr [esi + 28], 0
    jne monitor_exports_ready
    .byte 0x8d, 0x83
    .long BLOCK + user32_name - _native_display - IMAGE
    push eax
    call dword ptr [ebx + MODULE_HANDLE]
    test eax, eax
    jz unavailable_monitor
    mov edi, eax
    .byte 0x8d, 0x83
    .long BLOCK + from_window_name - _native_display - IMAGE
    push eax
    push edi
    call dword ptr [ebx + PROC_ADDRESS]
    mov [esi + 32], eax
    .byte 0x8d, 0x83
    .long BLOCK + monitor_info_name - _native_display - IMAGE
    push eax
    push edi
    call dword ptr [ebx + PROC_ADDRESS]
    mov [esi + 36], eax
    .byte 0x8d, 0x83
    .long BLOCK + display_settings_name - _native_display - IMAGE
    push eax
    push edi
    call dword ptr [ebx + PROC_ADDRESS]
    mov [esi + 40], eax
    mov dword ptr [esi + 28], 1
monitor_exports_ready:
    cmp dword ptr [esi + 32], 0
    je unavailable_monitor
    cmp dword ptr [esi + 36], 0
    je unavailable_monitor
    cmp dword ptr [esi + 40], 0
    je unavailable_monitor
    push 2
    push dword ptr [esi + 4]
    call dword ptr [esi + 32]
    test eax, eax
    jz unavailable_monitor
    mov edx, eax
    # MONITORINFOEXW (104 bytes) followed by DEVMODEW (220 bytes).
    sub esp, 324
    mov edi, esp
    xor eax, eax
    mov ecx, 81
    rep stosd
    mov dword ptr [esp], 104
    mov eax, esp
    push eax
    push edx
    call dword ptr [esi + 36]
    test eax, eax
    jz bad_monitor_mode
    lea eax, [esp + 104]
    mov word ptr [eax + 68], 220
    lea edx, [esp + 40]
    push eax
    push -1
    push edx
    call dword ptr [esi + 40]
    test eax, eax
    jz bad_monitor_mode
    mov eax, [esp + 288]     # 104 + DEVMODEW.dmDisplayFrequency
    add esp, 324
    ret
bad_monitor_mode:
    add esp, 324
unavailable_monitor:
    xor eax, eax
    ret

# Use the desktop frequency as the preference even at a different resolution.
desktop_profile:
    mov dword ptr [ebp - 0x28], 0
    sub esp, 16
    mov eax, esp
    push eax
    push 0
    push edi
    mov eax, [edi]
    call dword ptr [eax + 0x20]
    test eax, eax
    js desktop_ready
    mov eax, [esp + 8]
    cmp eax, 1
    jbe desktop_ready
    mov [ebp - 0x28], eax
desktop_ready:
    add esp, 16
    mov eax, [edi]
    mov ecx, [eax + 0x18]
    jump_game 0x939222

.macro abs_eax
    cdq
    xor eax, edx
    sub eax, edx
.endm

# Prefer the requested dimensions, then the nearest supported frequency.
# On a refresh tie, keep the lower mode instead of raising it.
compare_mode:
    cmp dword ptr [ebp - 0xc], 1
    jbe next_mode
    cmp dword ptr [esi], 0
    je accept_mode
    mov eax, [ebp - 0x14]
    sub eax, [ebp + 8]
    abs_eax
    mov ecx, eax
    mov eax, [ebp - 0x10]
    sub eax, [ebp + 12]
    abs_eax
    add ecx, eax
    mov eax, [esi]
    sub eax, [ebp + 8]
    abs_eax
    mov ebx, eax
    mov eax, [esi + 4]
    sub eax, [ebp + 12]
    abs_eax
    add ebx, eax
    cmp ecx, ebx
    jb accept_mode
    ja next_mode
    cmp dword ptr [ebp - 0x28], 0
    je highest_supported
    mov eax, [ebp - 0xc]
    sub eax, [ebp - 0x28]
    abs_eax
    mov ecx, eax
    mov eax, [esi + 8]
    sub eax, [ebp - 0x28]
    abs_eax
    cmp ecx, eax
    jb accept_mode
    ja next_mode
    mov eax, [ebp - 0xc]
    cmp eax, [esi + 8]
    jb accept_mode
    jmp next_mode
highest_supported:
    mov eax, [ebp - 0xc]
    cmp eax, [esi + 8]
    jbe next_mode
accept_mode:
    mov eax, [ebp - 0x14]
    mov [esi], eax
    mov eax, [ebp - 0x10]
    mov [esi + 4], eax
    mov eax, [ebp - 0xc]
    mov [esi + 8], eax
    mov eax, [ebp - 8]
    mov [esi + 12], eax
next_mode:
    jump_game 0x939290

# Create the same D3D buffers at up to twice their stock allocation.
# The driver's memory figure is advisory. Allocation must still succeed.
grow_vertex:
    mov eax, [ecx + 0x68]
    jmp grow_buffer
grow_index:
    mov eax, [ecx + 0x6c]
grow_buffer:
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    mov edi, eax
    mov esi, [ebp + 12]
    load_base ebx
    cmp dword ptr [ebp + 32], 0
    jne original_size
    mov eax, [ebp + 8]
    mov ecx, [eax]
    push eax
    call dword ptr [ecx + 0x10]   # IDirect3DDevice9::GetAvailableTextureMem
    cmp eax, 0x08000000
    jb original_size
    shl esi, 1
    call allocate_buffer
    test eax, eax
    jns expanded_buffer
    lock inc dword ptr [ebx + BUFFER_STATS + 4]
    mov esi, [ebp + 12]
original_size:
    call allocate_buffer
    jmp buffer_done
expanded_buffer:
    lock inc dword ptr [ebx + BUFFER_STATS]
    lock add dword ptr [ebx + BUFFER_STATS + 8], esi
buffer_done:
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret 28

allocate_buffer:
    push dword ptr [ebp + 32]
    push dword ptr [ebp + 28]
    push dword ptr [ebp + 24]
    push dword ptr [ebp + 20]
    push dword ptr [ebp + 16]
    push esi
    push dword ptr [ebp + 8]
    call edi
    ret

.p2align 2, 0xcc
locale_table:
    .long lang_ja_rate - locale_table, lang_ja_auto - locale_table
    .long lang_enUS_rate - locale_table, lang_enUS_auto - locale_table
    .long lang_en_rate - locale_table, lang_en_auto - locale_table
    .long lang_de_rate - locale_table, lang_de_auto - locale_table
    .long lang_fr_rate - locale_table, lang_fr_auto - locale_table
    .long lang_es_rate - locale_table, lang_es_auto - locale_table
    .long lang_zhTW_rate - locale_table, lang_zhTW_auto - locale_table
    .long lang_zhCN_rate - locale_table, lang_zhCN_auto - locale_table
    .long lang_it_rate - locale_table, lang_it_auto - locale_table
lang_ja_rate:
    .byte 0xe3, 0x83, 0xa2, 0xe3, 0x83, 0x8b, 0xe3, 0x82, 0xbf, 0xe3, 0x83, 0xbc, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_ja_auto:
    .byte 0xe3, 0x83, 0xa2, 0xe3, 0x83, 0x8b, 0xe3, 0x82, 0xbf, 0xe3, 0x83, 0xbc, 0xe8, 0x87, 0xaa, 0xe5, 0x8b, 0x95, 0
lang_enUS_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x74, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_enUS_auto:
    .byte 0x41, 0x75, 0x74, 0x6f, 0x20, 0x6d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0
lang_en_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x74, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_en_auto:
    .byte 0x41, 0x75, 0x74, 0x6f, 0x20, 0x6d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0
lang_de_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x6d, 0x69, 0x74, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_de_auto:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x75, 0x74, 0x6f, 0x6d, 0x61, 0x74, 0x69, 0x73, 0x63, 0x68, 0
lang_fr_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x65, 0x75, 0x72, 0x20, 0xc3, 0xa0, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_fr_auto:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x65, 0x75, 0x72, 0x20, 0x61, 0x75, 0x74, 0x6f, 0x6d, 0x61, 0x74, 0x69, 0x71, 0x75, 0x65, 0
lang_es_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_es_auto:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x75, 0x74, 0x6f, 0x6d, 0xc3, 0xa1, 0x74, 0x69, 0x63, 0x6f, 0
lang_zhTW_rate:
    .byte 0xe9, 0xa1, 0xaf, 0xe7, 0xa4, 0xba, 0xe5, 0x99, 0xa8, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_zhTW_auto:
    .byte 0xe9, 0xa1, 0xaf, 0xe7, 0xa4, 0xba, 0xe5, 0x99, 0xa8, 0xe8, 0x87, 0xaa, 0xe5, 0x8b, 0x95, 0
lang_zhCN_rate:
    .byte 0xe6, 0x98, 0xbe, 0xe7, 0xa4, 0xba, 0xe5, 0x99, 0xa8, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_zhCN_auto:
    .byte 0xe6, 0x98, 0xbe, 0xe7, 0xa4, 0xba, 0xe5, 0x99, 0xa8, 0xe8, 0x87, 0xaa, 0xe5, 0x8a, 0xa8, 0
lang_it_rate:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x20, 0x25, 0x75, 0x20, 0x48, 0x7a, 0
lang_it_auto:
    .byte 0x4d, 0x6f, 0x6e, 0x69, 0x74, 0x6f, 0x72, 0x20, 0x61, 0x75, 0x74, 0x6f, 0x6d, 0x61, 0x74, 0x69, 0x63, 0x6f, 0
user32_name:           .asciz "user32.dll"
from_window_name:      .asciz "MonitorFromWindow"
monitor_info_name:     .asciz "GetMonitorInfoW"
display_settings_name: .asciz "EnumDisplaySettingsW"
