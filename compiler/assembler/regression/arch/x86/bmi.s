.code64
andn %r9, %rax, %r12            # out: c4 42 f8 f2 e1
andnl (%rdi), %eax, %ecx        # out: c4 e2 78 f2 0f
bextr %rcx, (%rsi,%r9,2), %rdx  # out: c4 a2 f0 f7 14 4e
bextrl %r8d, %eax, %ebx         # out: c4 e2 38 f7 d8
blsr %rax, %r15                 # out: c4 e2 80 f3 c8
blsmskl 4(%r13), %ecx           # out: c4 c2 70 f3 55 04
blsiq (%r8), %rdx               # out: c4 c2 e8 f3 18
tzcnt %rax, %rcx                # out: f3 48 0f bc c8
tzcntl (%rdi), %r9d             # out: f3 44 0f bc 0f
tzcntw %cx, %ax                 # out: 66 f3 0f bc c1
bzhi %r10, %r11, %r12           # out: c4 42 a8 f5 e3
bzhil %eax, 8(%rsp), %ecx       # out: c4 e2 78 f5 4c 24 08
mulx %rbx, %rcx, %rdx           # out: c4 e2 f3 f6 d3
mulxq 16(%rsi), %r8, %r9        # out: c4 62 bb f6 4e 10
pdep %eax, %r8d, %ecx           # out: c4 e2 3b f5 c8
pext (%rdi), %rax, %rcx         # out: c4 e2 fa f5 0f
rorx $53, %rax, %r10            # out: c4 63 fb f0 d0 35
rorxl $7, (%r12), %ecx          # out: c4 c3 7b f0 0c 24 07
sarx %rax, %rbx, %rcx           # out: c4 e2 fa f7 cb
shlxq %r15, (%rdi), %rbp        # out: c4 e2 81 f7 2f
shrxq %r15, %rbp, %r15          # out: c4 62 83 f7 fd
shrx %ecx, %r9d, %eax           # out: c4 c2 73 f7 c1
.code32
andn %ecx, %eax, %edx           # out: c4 e2 78 f2 d1
blsr (%eax), %edi               # out: c4 e2 40 f3 08
tzcnt %ecx, %eax                # out: f3 0f bc c1
mulx 4(%esp), %ecx, %edx        # out: c4 e2 73 f6 54 24 04
rorx $3, %esi, %ebp             # out: c4 e3 7b f0 ee 03
shlx %eax, (%ebx,%ecx,4), %edx  # out: c4 e2 79 f7 14 8b
