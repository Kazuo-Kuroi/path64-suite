.code64
movl 8+(%rax), %ecx             # out: 8b 48 08
movl 8-(%rax), %ecx             # out: 8b 48 08
movl -4+(%rbp), %ecx            # out: 8b 4d fc
movl 8+(,%rax,4), %ecx          # out: 8b 0c 85 08 00 00 00
movl 4+8+(%rax,%rbx,2), %ecx    # out: 8b 4c 58 0c
movl %fs:8+(%rax), %ecx         # out: 64 8b 48 08
movq %rax, 8+(%r12)             # out: 49 89 44 24 08
movl 8+4(%rax), %ecx            # out: 8b 48 0c
movl 8+(4)(%rax), %ecx          # out: 8b 48 0c
movl 8+(4+2)(%rax), %ecx        # out: 8b 48 0e
