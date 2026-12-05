.intel_syntax noprefix
.text
.globl _select_desktop_refresh
_select_desktop_refresh:
    mov dword ptr [ebp - 0x28], 60
    sub esp, 16
    mov eax, esp
    push eax
    push 0
    push edi
    mov eax, [edi]
    call dword ptr [eax + 0x20]  # IDirect3D9::GetAdapterDisplayMode(0, &mode)
    test eax, eax
    js done
    mov eax, [esp]
    cmp eax, [ebp + 8]
    jne done
    mov eax, [esp + 4]
    cmp eax, [ebp + 12]
    jne done
    cmp dword ptr [esp + 12], 22  # Same format as the game's enumeration.
    jne done
    mov eax, [esp + 8]
    test eax, eax
    jz done
    mov [ebp - 0x28], eax
done:
    add esp, 16
    mov eax, [edi]
    mov ecx, [eax + 0x18]  # Restore the displaced GetAdapterModeCount setup.
