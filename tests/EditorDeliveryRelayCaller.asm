EXTERN EditorDeliveryRelay:PROC
PUBLIC CallEditorDeliveryRelay

.code
CallEditorDeliveryRelay PROC FRAME
    push r12
    .pushreg r12
    sub rsp, 20h
    .allocstack 20h
    .endprolog
    mov r12, [rsp+50h]
    mov rax, [rsp+58h]
    lea r10, AfterRelay
    mov [rax], r10
    call EditorDeliveryRelay
AfterRelay:
    add rsp, 20h
    pop r12
    ret
CallEditorDeliveryRelay ENDP
END
