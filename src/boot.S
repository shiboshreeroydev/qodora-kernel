/* Qodora Kernel boot + interrupt stubs (GNU as, AT&T syntax)
   Designed and developed by Shiboshree Roy */
.set MB_MAGIC, 0x1BADB002
.set MB_FLAGS, 0x3            /* page align + memory info */
.set MB_CHECK, -(MB_MAGIC + MB_FLAGS)

.section .multiboot
.align 4
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECK

.section .bss
.align 16
stack_bottom:
.skip 65536
stack_top:

.section .text
.globl _start
_start:
    mov $stack_top, %esp
    push %ebx                 /* multiboot info pointer */
    push %eax                 /* multiboot magic */
    call kernel_main
    cli
1:  hlt
    jmp 1b

/* ---- GDT / IDT loaders ---- */
.globl gdt_flush
gdt_flush:
    mov 4(%esp), %eax
    lgdt (%eax)
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss
    ljmp $0x08, $.flush_done
.flush_done:
    ret

.globl idt_flush
idt_flush:
    mov 4(%esp), %eax
    lidt (%eax)
    ret

/* ---- TSS loader ---- */
.globl tss_flush
tss_flush:
    mov $0x28, %ax
    ltr %ax
    ret

/* ---- Ring-3 entry / exit ----
   void enter_user_mode(uint32_t eip, uint32_t user_esp,
                        uint32_t *saved_kernel_esp)
   Saves callee-saved registers + return address on the kernel stack,
   stores that stack pointer, then irets to CPL3. The exit syscall
   calls resume_kernel(saved_esp) which unwinds back to the caller. */
.globl enter_user_mode
enter_user_mode:
    push %ebx
    push %esi
    push %edi
    push %ebp
    mov 28(%esp), %eax          /* saved_kernel_esp pointer */
    mov %esp, (%eax)
    mov 24(%esp), %ecx          /* user_esp */
    mov 20(%esp), %edx          /* user eip */
    mov $0x23, %ax              /* user data selector | RPL3 */
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    push $0x23                  /* SS */
    push %ecx                   /* user ESP */
    pushf
    pop %eax
    or $0x200, %eax             /* IF=1 in user mode */
    push %eax                   /* EFLAGS */
    push $0x1B                  /* user code selector | RPL3 */
    push %edx                   /* EIP */
    iret

/* void resume_kernel(uint32_t saved_esp) — never returns to caller;
   returns from enter_user_mode instead. */
.globl resume_kernel
resume_kernel:
    mov 4(%esp), %esp
    mov $0x10, %ax              /* restore kernel data segments */
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    sti                         /* syscall gate ran with IF=0 */
    pop %ebp
    pop %edi
    pop %esi
    pop %ebx
    ret

/* ---- Cooperative context switch ----
   void context_switch(uint32_t *old_esp, uint32_t new_esp) */
.globl context_switch
context_switch:
    mov 4(%esp), %eax
    mov 8(%esp), %edx
    pushf
    pusha
    mov %esp, (%eax)
    mov %edx, %esp
    popa
    popf
    ret

/* ---- Interrupt stubs ---- */
.macro ISR_NOERR num
.globl isr\num
isr\num:
    cli
    push $0
    push $\num
    jmp isr_common
.endm

.macro ISR_ERR num
.globl isr\num
isr\num:
    cli
    push $\num
    jmp isr_common
.endm

.macro IRQ num, irqnum
.globl irq\num
irq\num:
    cli
    push $0
    push $\irqnum
    jmp irq_common
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_NOERR 21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_NOERR 29
ISR_NOERR 30
ISR_NOERR 31
IRQ 0, 32
IRQ 1, 33

/* ---- Syscall gate int 0x80 (IDT DPL3, callable from ring 3) ---- */
.globl syscall_stub
syscall_stub:
    cli
    push $0                     /* dummy err */
    push $128                   /* int_no */
    pusha
    mov %ds, %ax
    push %eax
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    push %esp                   /* struct regs* (ds field is on top) */
    call syscall_handler
    add $4, %esp
    pop %eax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    popa                        /* eax = syscall return value */
    add $8, %esp
    sti
    iret

isr_common:
    pusha
    mov %ds, %ax
    push %eax
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    call isr_handler
    pop %eax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    popa
    add $8, %esp
    sti
    iret

irq_common:
    pusha
    mov %ds, %ax
    push %eax
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    call irq_handler
    pop %eax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    popa
    add $8, %esp
    sti
    iret

.section .note.GNU-stack,"",@progbits
