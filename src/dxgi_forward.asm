EXTERN resolve_dxgi:PROC
.const
n_ApplyCompatResolutionQuirking BYTE "ApplyCompatResolutionQuirking",0
n_CompatString BYTE "CompatString",0
n_CompatValue BYTE "CompatValue",0
n_DXGID3D10CreateDevice BYTE "DXGID3D10CreateDevice",0
n_DXGID3D10CreateLayeredDevice BYTE "DXGID3D10CreateLayeredDevice",0
n_DXGID3D10GetLayeredDeviceSize BYTE "DXGID3D10GetLayeredDeviceSize",0
n_DXGID3D10RegisterLayers BYTE "DXGID3D10RegisterLayers",0
n_DXGIDeclareAdapterRemovalSupport BYTE "DXGIDeclareAdapterRemovalSupport",0
n_DXGIDumpJournal BYTE "DXGIDumpJournal",0
n_DXGIGetDebugInterface1 BYTE "DXGIGetDebugInterface1",0
n_DXGIReportAdapterConfiguration BYTE "DXGIReportAdapterConfiguration",0
n_PIXBeginCapture BYTE "PIXBeginCapture",0
n_PIXEndCapture BYTE "PIXEndCapture",0
n_PIXGetCaptureState BYTE "PIXGetCaptureState",0
n_SetAppCompatStringPointer BYTE "SetAppCompatStringPointer",0
n_UpdateHMDEmulationStatus BYTE "UpdateHMDEmulationStatus",0
.code
PUBLIC forward_ApplyCompatResolutionQuirking
forward_ApplyCompatResolutionQuirking PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_ApplyCompatResolutionQuirking
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_ApplyCompatResolutionQuirking
    jmp rax
missing_ApplyCompatResolutionQuirking:
    mov eax, 80004001h
    ret
forward_ApplyCompatResolutionQuirking ENDP
PUBLIC forward_CompatString
forward_CompatString PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_CompatString
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_CompatString
    jmp rax
missing_CompatString:
    mov eax, 80004001h
    ret
forward_CompatString ENDP
PUBLIC forward_CompatValue
forward_CompatValue PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_CompatValue
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_CompatValue
    jmp rax
missing_CompatValue:
    mov eax, 80004001h
    ret
forward_CompatValue ENDP
PUBLIC forward_DXGID3D10CreateDevice
forward_DXGID3D10CreateDevice PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGID3D10CreateDevice
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGID3D10CreateDevice
    jmp rax
missing_DXGID3D10CreateDevice:
    mov eax, 80004001h
    ret
forward_DXGID3D10CreateDevice ENDP
PUBLIC forward_DXGID3D10CreateLayeredDevice
forward_DXGID3D10CreateLayeredDevice PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGID3D10CreateLayeredDevice
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGID3D10CreateLayeredDevice
    jmp rax
missing_DXGID3D10CreateLayeredDevice:
    mov eax, 80004001h
    ret
forward_DXGID3D10CreateLayeredDevice ENDP
PUBLIC forward_DXGID3D10GetLayeredDeviceSize
forward_DXGID3D10GetLayeredDeviceSize PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGID3D10GetLayeredDeviceSize
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGID3D10GetLayeredDeviceSize
    jmp rax
missing_DXGID3D10GetLayeredDeviceSize:
    mov eax, 80004001h
    ret
forward_DXGID3D10GetLayeredDeviceSize ENDP
PUBLIC forward_DXGID3D10RegisterLayers
forward_DXGID3D10RegisterLayers PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGID3D10RegisterLayers
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGID3D10RegisterLayers
    jmp rax
missing_DXGID3D10RegisterLayers:
    mov eax, 80004001h
    ret
forward_DXGID3D10RegisterLayers ENDP
PUBLIC forward_DXGIDeclareAdapterRemovalSupport
forward_DXGIDeclareAdapterRemovalSupport PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGIDeclareAdapterRemovalSupport
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGIDeclareAdapterRemovalSupport
    jmp rax
missing_DXGIDeclareAdapterRemovalSupport:
    mov eax, 80004001h
    ret
forward_DXGIDeclareAdapterRemovalSupport ENDP
PUBLIC forward_DXGIDumpJournal
forward_DXGIDumpJournal PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGIDumpJournal
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGIDumpJournal
    jmp rax
missing_DXGIDumpJournal:
    mov eax, 80004001h
    ret
forward_DXGIDumpJournal ENDP
PUBLIC forward_DXGIGetDebugInterface1
forward_DXGIGetDebugInterface1 PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGIGetDebugInterface1
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGIGetDebugInterface1
    jmp rax
missing_DXGIGetDebugInterface1:
    mov eax, 80004001h
    ret
forward_DXGIGetDebugInterface1 ENDP
PUBLIC forward_DXGIReportAdapterConfiguration
forward_DXGIReportAdapterConfiguration PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_DXGIReportAdapterConfiguration
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_DXGIReportAdapterConfiguration
    jmp rax
missing_DXGIReportAdapterConfiguration:
    mov eax, 80004001h
    ret
forward_DXGIReportAdapterConfiguration ENDP
PUBLIC forward_PIXBeginCapture
forward_PIXBeginCapture PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_PIXBeginCapture
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_PIXBeginCapture
    jmp rax
missing_PIXBeginCapture:
    mov eax, 80004001h
    ret
forward_PIXBeginCapture ENDP
PUBLIC forward_PIXEndCapture
forward_PIXEndCapture PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_PIXEndCapture
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_PIXEndCapture
    jmp rax
missing_PIXEndCapture:
    mov eax, 80004001h
    ret
forward_PIXEndCapture ENDP
PUBLIC forward_PIXGetCaptureState
forward_PIXGetCaptureState PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_PIXGetCaptureState
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_PIXGetCaptureState
    jmp rax
missing_PIXGetCaptureState:
    mov eax, 80004001h
    ret
forward_PIXGetCaptureState ENDP
PUBLIC forward_SetAppCompatStringPointer
forward_SetAppCompatStringPointer PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_SetAppCompatStringPointer
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_SetAppCompatStringPointer
    jmp rax
missing_SetAppCompatStringPointer:
    mov eax, 80004001h
    ret
forward_SetAppCompatStringPointer ENDP
PUBLIC forward_UpdateHMDEmulationStatus
forward_UpdateHMDEmulationStatus PROC FRAME
    sub rsp, 88h
    .allocstack 88h
    .endprolog
    mov [rsp+20h], rcx
    mov [rsp+28h], rdx
    mov [rsp+30h], r8
    mov [rsp+38h], r9
    movdqu xmmword ptr [rsp+40h], xmm0
    movdqu xmmword ptr [rsp+50h], xmm1
    movdqu xmmword ptr [rsp+60h], xmm2
    movdqu xmmword ptr [rsp+70h], xmm3
    lea rcx, n_UpdateHMDEmulationStatus
    call resolve_dxgi
    mov rcx, [rsp+20h]
    mov rdx, [rsp+28h]
    mov r8, [rsp+30h]
    mov r9, [rsp+38h]
    movdqu xmm0, xmmword ptr [rsp+40h]
    movdqu xmm1, xmmword ptr [rsp+50h]
    movdqu xmm2, xmmword ptr [rsp+60h]
    movdqu xmm3, xmmword ptr [rsp+70h]
    add rsp, 88h
    test rax, rax
    jz missing_UpdateHMDEmulationStatus
    jmp rax
missing_UpdateHMDEmulationStatus:
    mov eax, 80004001h
    ret
forward_UpdateHMDEmulationStatus ENDP
END
