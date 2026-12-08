.macro name16 name
1: .ascii "\name"
   .zero 16-(.-1b)
.endm
.macro segment name, sections, va, vm, off, fs, max, prot
    .long 1,56+68*\sections
    name16 \name
    .long \va,\vm,\off,\fs,\max,\prot,\sections,0
.endm
.macro section name, seg, va, size, off, flags, first=0, stride=0
    name16 \name
    name16 \seg
    .long \va,\size,\off,2,0,0,\flags,\first,\stride
.endm
