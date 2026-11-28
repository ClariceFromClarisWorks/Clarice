Using multiversal interfaces

/src/work/layout-span-long/Clarice.code.bin.gdb:     file format elf32-m68k


Disassembly of section .text:

00001c52 <input_position>:
    1c52:	48e7 1f3a      	moveml %d3-%d7/%a2-%a4/%fp,%sp@-
    1c56:	262f 0028      	movel %sp@(40),%d3
    1c5a:	2a39 0004 4fe2 	movel 44fe2 <columns>,%d5
    1c60:	45f9 0002 5db8 	lea 25db8 <__divsi3>,%a2
    1c66:	2f05           	movel %d5,%sp@-
    1c68:	2f03           	movel %d3,%sp@-
    1c6a:	4e92           	jsr %a2@
    1c6c:	508f           	addql #8,%sp
    1c6e:	2800           	movel %d0,%d4
    1c70:	47f9 0002 5e18 	lea 25e18 <__modsi3>,%a3
    1c76:	2f05           	movel %d5,%sp@-
    1c78:	2f03           	movel %d3,%sp@-
    1c7a:	4e93           	jsr %a3@
    1c7c:	508f           	addql #8,%sp
    1c7e:	2600           	movel %d0,%d3
    1c80:	7c00           	moveq #0,%d6
    1c82:	bcaf 002c      	cmpl %sp@(44),%d6
    1c86:	6d12           	blts 1c9a <input_position+0x48>
    1c88:	206f 0030      	moveal %sp@(48),%a0
    1c8c:	2084           	movel %d4,%a0@
    1c8e:	206f 0034      	moveal %sp@(52),%a0
    1c92:	2083           	movel %d3,%a0@
    1c94:	4cdf 5cf8      	moveml %sp@+,%d3-%d7/%a2-%a4/%fp
    1c98:	4e75           	rts
    1c9a:	2c6f 002c      	moveal %sp@(44),%fp
    1c9e:	9dc6           	subal %d6,%fp
    1ca0:	2f0e           	movel %fp,%sp@-
    1ca2:	4878 000a      	pea a <_entry_trampoline+0xa>
    1ca6:	2006           	movel %d6,%d0
    1ca8:	0680 0005 0dd6 	addil #331222,%d0
    1cae:	2f00           	movel %d0,%sp@-
    1cb0:	4eb9 0003 37ea 	jsr 337ea <memchr>
    1cb6:	4fef 000c      	lea %sp@(12),%sp
    1cba:	2e00           	movel %d0,%d7
    1cbc:	672e           	beqs 1cec <input_position+0x9a>
    1cbe:	0480 0005 0dd6 	subil #331222,%d0
    1cc4:	2c40           	moveal %d0,%fp
    1cc6:	9dc6           	subal %d6,%fp
    1cc8:	2c00           	movel %d0,%d6
    1cca:	d68e           	addl %fp,%d3
    1ccc:	2f05           	movel %d5,%sp@-
    1cce:	2f03           	movel %d3,%sp@-
    1cd0:	4e92           	jsr %a2@
    1cd2:	508f           	addql #8,%sp
    1cd4:	d880           	addl %d0,%d4
    1cd6:	2f05           	movel %d5,%sp@-
    1cd8:	2f03           	movel %d3,%sp@-
    1cda:	4e93           	jsr %a3@
    1cdc:	508f           	addql #8,%sp
    1cde:	2600           	movel %d0,%d3
    1ce0:	4a87           	tstl %d7
    1ce2:	679e           	beqs 1c82 <input_position+0x30>
    1ce4:	5284           	addql #1,%d4
    1ce6:	5286           	addql #1,%d6
    1ce8:	7600           	moveq #0,%d3
    1cea:	6096           	bras 1c82 <input_position+0x30>
    1cec:	2c2f 002c      	movel %sp@(44),%d6
    1cf0:	60d8           	bras 1cca <input_position+0x78>
