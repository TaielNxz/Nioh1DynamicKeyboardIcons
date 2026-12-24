EXTERN DeliverEditorPrompt:PROC
PUBLIC EditorDeliveryRelay

.code
EditorDeliveryRelay PROC FRAME
    sub rsp, 38h
    .allocstack 38h
    .endprolog
    ; The first four arguments stay in their incoming registers.
    mov rax, [rsp+38h]
    mov [rsp+20h], rax
    mov [rsp+28h], r12
    call DeliverEditorPrompt
    add rsp, 38h
    ret
EditorDeliveryRelay ENDP
END
