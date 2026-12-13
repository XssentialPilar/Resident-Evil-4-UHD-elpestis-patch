    .text

    # These adapters branch on the settings without modifying executable
    # instructions when the player changes an option.
    .macro option mask, disabled
    pushfl
    testl $\mask, _extrasMask
    jz \disabled
    popfl
    .endm

    .globl _shimPickup
_shimPickup:
    option 1, .LpickupOff
    ret
.LpickupOff:
    popfl
    jmp *_extrasPickupOriginal

    .globl _shimFilter
_shimFilter:
    option 2, .LfilterOff
    ret
.LfilterOff:
    popfl
    jmp *_extrasFilterOriginal

    .globl _shimSharp
_shimSharp:
    option 4, .LsharpOff
    movl _extrasSharpBuffer, %edx
    movl (%edx), %edx
    ret
.LsharpOff:
    popfl
    movl _extrasOriginalBuffer, %edx
    movl (%edx), %edx
    ret

    .globl _shimGrain
_shimGrain:
    option 8, .LgrainOff
    ret
.LgrainOff:
    popfl
    pushl %ebp
    movl %esp, %ebp
    subl $0x68, %esp
    jmp *_extrasAfterGrain

    .globl _shimWater
_shimWater:
    option 16, .LwaterOff
    pushl %eax
    movl _extrasWaterScale, %eax
    fmull (%eax)
    popl %eax
    ret
.LwaterOff:
    popfl
    pushl %eax
    movl _extrasOriginalWater, %eax
    fmull (%eax)
    popl %eax
    ret

    .globl _shimQuit
_shimQuit:
    option 32, .LquitOff
    pushl $0x0a
    jmp .Lquit
.LquitOff:
    popfl
    pushl $0x5a
.Lquit:
    pushl %ebx
    call *_extrasQuitOriginal
    jmp *_extrasAfterQuit

    # AL is already known to be above the negative threshold. Keep the
    # game's signed positive comparison and direction bits even with bit 6 on.
    .macro stickAxis label, offset, direction
    .globl \label
\label:
    cmpb %al, -0x501(%ebp)
    jge 1f
    orl $\direction, 0x14(%esi)
    ret
1:
    option 64, 2f
    ret
2:
    popfl
    movb $0, \offset(%esi)
    ret
    .endm
    stickAxis _shimStickX, 8, 0x200000
    stickAxis _shimStickY, 9, 0x800000

    .globl _shimLogo
_shimLogo:
    option 128, .LlogoOriginal
    movb $0x1e, 1(%esi)
    popl %edi
    jmp *_extrasSkipLogo
.LlogoOriginal:
    popfl
    cmpl $230, 0x24(%esi)
    jmp *_extrasAfterLogoCompare

    .globl _shimParentSetup
_shimParentSetup:
    movl $7, 24(%esp)
    jmp *_extrasParentSetup

    .globl _shimParentRow
_shimParentRow:
    pushfl
    pushal
    call _extrasAppendRow
    popal
    popfl
    movl _extrasMenuSlot, %eax
    movl (%eax), %eax
    jmp *_extrasAfterParentRow

    .globl _shimParentHint
_shimParentHint:
    cmpl $4, %edx
    jb .LstockHint
    pushl %edx
    call _extrasEntranceHint
    addl $4, %esp
    jmp *_extrasAfterHint
.LstockHint:
    movl _extrasStockHints, %eax
    pushl (%eax,%edx,4)
    movl %ebx, %ecx
    call *_extrasFindString
    jmp *_extrasAfterHint

    .globl _shimParentSelect
_shimParentSelect:
    cmpl $3, %eax
    jbe .LstockSelection
    cmpl $6, %eax
    ja .Lreturn
    pushl %eax
    call _extrasEnter
    addl $4, %esp
    jmp *_extrasParentContinue
.LstockSelection:
    cmpl $3, %eax
    jmp *_extrasStockSelect
.Lreturn:
    jmp *_extrasParentReturn

    .globl _shimDispatch
_shimDispatch:
    movsbl 1(%esi), %eax
    cmpl $5, %eax
    jb .LstockPage
    cmpl $7, %eax
    ja .LstockPage
.LcustomPage:
    pushl %esi
    call _extrasFrame
    addl $4, %esp
    jmp *_extrasAfterPage
.LstockPage:
    cmpl $4, %eax
    jmp *_extrasStockPage

    .globl _shimSystemVolume
_shimSystemVolume:
    jmp _setSystemVolume

    .globl _shimMovieVolume
_shimMovieVolume:
    jmp _setMovieVolume

    # The two activity checks use ECX as a byte offset and a local output.
    .globl _shimCueActivity
_shimCueActivity:
    leal -4(%ebp), %edx
    pushl %edx
    pushl %ecx
    call _queryCueActivity
    addl $8, %esp
    ret

    # The caller reuses its index argument as the output of IXACT3Cue::GetState.
    .globl _shimCueStatus
_shimCueStatus:
    leal 8(%ebp), %edx
    pushl %edx
    pushl %ecx
    call _queryCueStatus
    addl $8, %esp
    ret

    # ESI owns the slot. Native code still clears the index, flags and tags.
    .globl _shimRetireCue
_shimRetireCue:
    pushl %esi
    call _retireCue
    addl $4, %esp
    ret

    .globl _shimAudioTick
_shimAudioTick:
    pushfl
    pushal
    call _updateDynamicVolume
    popal
    popfl
    jmp *_extrasAudioTickOriginal

    .globl _shimKnife
_shimKnife:
    option 256, .LknifeOriginal
    movl $85, 8(%esp)
    jmp *_extrasQuitOriginalSound
.LknifeOriginal:
    popfl
    jmp *_extrasQuitOriginalSound

    .globl _shimArmor
_shimArmor:
    option 512, .LarmorOriginal
    jmp *_skipArmor
.LarmorOriginal:
    popfl
    cmpb $2, 0x4fcb(%edx)
    jmp *_afterArmor

    .globl _shimSensitivity
_shimSensitivity:
    pushfl
    pushal
    call _optionAimScale
    popal
    popfl
    ret

    .globl _shimSprint
_shimSprint:
    pushfl
    pushl %eax
    pushl %edx
    pushl %ecx
    call _optionSprint
    addl $4, %esp
    movl %eax, %ecx
    popl %edx
    popl %eax
    popfl
    movl _sprintHeld, %ebx
    movl %ecx, (%ebx)
    movl -8(%ebx), %ebx
    jmp *_afterSprint

    .globl _shimFlip
_shimFlip:
    pushfl
    pushl %ecx
    pushl %edx
    call _optionInventoryFlip
    popl %edx
    popl %ecx
    testl %eax, %eax
    jnz .LkeyboardFlip
    popfl
    movl _flipInput, %eax
    movl (%eax), %eax
    jmp *_afterFlip
.LkeyboardFlip:
    popfl
    jmp *_rotateInventory

    .globl _shimAim
_shimAim:
    jmp _optionAim

    .globl _shimReload
_shimReload:
    jmp _optionReload

    .globl _shimVideoRows
_shimVideoRows:
    jmp _nativeVideoRows

    .globl _shimVideoHint
_shimVideoHint:
    pushl %edx
    pushl %edi
    call _nativeVideoHint
    addl $8, %esp
    jmp *_afterVideoHint

    .globl _shimVideoSelection
_shimVideoSelection:
    movb 0x160(%esi), %al
    cmpb $2, %al
    jb .LvideoSelectionDone
    je .LvsyncIndex
    decb %al
    jmp .LvideoSelectionDone
.LvsyncIndex:
    movb $127, %al
.LvideoSelectionDone:
    jmp *_afterVideoSelection

    .globl _shimVideoChoice
_shimVideoChoice:
    movsbl 2(%edi), %ecx
    cmpl $1, %ecx
    je .LcustomVideoEdit
    cmpl $127, %ecx
    jne .LstockVideoChoice
    movl $2, %ecx
.LcustomVideoEdit:
    leal -0xf0(%ebp), %eax
    pushl %eax
    pushl %ecx
    call _nativeVideoAdjust
    addl $8, %esp
    jmp *_videoBack
.LstockVideoChoice:
    cmpl $9, %ecx
    jmp *_afterVideoChoice

    .globl _shimControlSetup
_shimControlSetup:
    movl $7, 24(%esp)
    jmp *_extrasParentSetup

    .globl _shimControlRows
_shimControlRows:
    pushfl
    pushal
    call _nativeControlRows
    popal
    popfl
    movl _extrasMenuSlot, %eax
    movl (%eax), %eax
    jmp *_afterControlRows

    .globl _shimControlHint
_shimControlHint:
    pushl %ecx
    movzbl %bl, %eax
    pushl %eax
    pushl %edi
    call _nativeControlHint
    addl $12, %esp
    jmp *_afterControlHint

    .globl _shimControlAdjust
_shimControlAdjust:
    pushl %eax
    pushl %eax
    call _nativeControlAdjust
    addl $4, %esp
    testl %eax, %eax
    popl %eax
    jnz .LcontrolEnd
    movb 0x160(%eax), %dl
    jmp *_afterControlAdjust
.LcontrolEnd:
    jmp *_controlEnd

    .globl _shimStartInterval
_shimStartInterval:
    pushfl
    pushal
    pushl %eax
    call _optionStartupInterval
    addl $4, %esp
    movl _presentInterval, %edx
    movl %eax, (%edx)
    popal
    popfl
    ret

    .globl _shimStartWindow
_shimStartWindow:
    pushfl
    pushal
    movl _startupWindow, %edx
    movl %eax, (%edx)
    pushl %eax
    call _optionStartupWindow
    addl $4, %esp
    popal
    popfl
    jmp *_afterStartupWindow

    .globl _shimDisplayReset
_shimDisplayReset:
    jmp _optionDisplayReset

    .globl _shimMoveWindow
_shimMoveWindow:
    jmp "_optionMoveWindow@24"

#ifdef ELP_PS_PROMPTS
    # Keep the stock thiscall lookup and its single stack argument intact
    # when the active controller requires the localized Xbox 360 name.
    .globl _shimFooter
_shimFooter:
    pushl 4(%esp)
    call *_extrasFindString
    pushl %eax
    call _promptFooter
    addl $4, %esp
    ret $4

    .globl _shimControllerName
_shimControllerName:
    pushl %ecx
    call _nativeControllerName
    popl %ecx
    testl %eax, %eax
    jz .LstockController
    ret $4
.LstockController:
    jmp *_extrasFindString

    .globl _shimDirectPad
_shimDirectPad:
    pushfl
    pushal
    call _promptDirectPad
    popal
    popfl
    ret

    .globl _shimPromptLoad
_shimPromptLoad:
    jmp "_promptLoad@60"

    # Only the active texture changes, before both of GX's binding caches.
    .macro selectTexture reg
    pushl %eax
    pushl %ecx
    pushl %edx
    pushl \reg
    call _promptSelect
    addl $4, %esp
    movl %eax, \reg
    popl %edx
    popl %ecx
    popl %eax
    .endm

    .globl _shimMenuTexture
_shimMenuTexture:
    movl 12(%ebp), %edi
    movl %ecx, %ebx
    selectTexture %edi
    ret

    .globl _shimPageTexture
_shimPageTexture:
    selectTexture %esi
    cmpl 12(%eax), %esi
    leal 12(%eax), %edi
    ret

    .globl _shimQuadTexture
_shimQuadTexture:
    movl %eax, %esi
    .globl _shimSpriteTexture
_shimSpriteTexture:
    selectTexture %esi
    movl _promptStateAddress, %edi
    movl (%edi), %edi
    ret

    .globl _shimPanelTexture
_shimPanelTexture:
    selectTexture %ebx
    movl _promptStateAddress, %esi
    movl (%esi), %esi
    ret

    .globl _shimPromptBind
_shimPromptBind:
    pushl %ecx
    pushl %edx
    pushl %edi
    call _promptSelect
    addl $4, %esp
    movl %eax, %edi
    popl %edx
    popl %ecx
    movl _promptStateAddress, %eax
    movl (%eax), %eax
    ret

    .globl _shimPromptState
_shimPromptState:
    pushl %eax
    pushl %ecx
    pushl %edx
    pushl %esi
    call _promptSelect
    addl $4, %esp
    movl %eax, %esi
    popl %edx
    popl %ecx
    popl %eax
    cmpl 12(%eax,%edi,4), %esi
    leal 12(%eax,%edi,4), %ebx
    ret

    # ECX still contains the active slot times the 0x58-byte state stride.
    .globl _shimPromptInput
_shimPromptInput:
    pushal
    pushl %ecx
    call _promptSlot
    addl $4, %esp
    popal
    movl -4(%ebp), %ecx
    xorl %ebp, %ecx
    ret
#endif
