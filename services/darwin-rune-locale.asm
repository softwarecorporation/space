; x86_64 macOS 10.12 runetype.h layout. Values derived from Apple's
; Libc-1158.1.2, locale/FreeBSD/table.c (_DefaultRuneLocale, not _DefaultRuneXLocale):
; https://github.com/apple-oss-distributions/Libc/blob/337e89574a59b5259d3c953a425bbd3bb2ffff04/locale/FreeBSD/table.c#L46-L249
; ARMV6 emits the unpadded 32-bit Libc-391.5.22 object. Its three cached
; arrays match byte for byte; its magic, pointer widths and tail differ.
;
; Copyright (c) 1993
;     The Regents of the University of California.  All rights reserved.
;
; This code is derived from software contributed to Berkeley by
; Paul Borman at Krystal Technologies.
;
; Redistribution and use in source and binary forms, with or without
; modification, are permitted provided that the following conditions
; are met:
; 1. Redistributions of source code must retain the above copyright
;    notice, this list of conditions and the following disclaimer.
; 2. Redistributions in binary form must reproduce the above copyright
;    notice, this list of conditions and the following disclaimer in the
;    documentation and/or other materials provided with the distribution.
; 4. Neither the name of the University nor the names of its contributors
;    may be used to endorse or promote products derived from this software
;    without specific prior written permission.
;
; THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
; ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
; IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
; ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
; FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
; DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
; OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
; HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
; LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
; OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
; SUCH DAMAGE.

bits 64
%ifidn __OUTPUT_FORMAT__, bin
section .rodata align=4096
%else
section .rodata progbits alloc nowrite noexec align=4096
global _DefaultRuneLocale:data (_DefaultRuneLocale.end - _DefaultRuneLocale)
%endif

_DefaultRuneLocale:
%ifdef ARMV6
    db 'RuneMagi'
%else
    db 'RuneMagA'
%endif
    db 'NONE'
    times 32-4 db 0
%ifdef ARMV6
    dd 0, 0
%else
    dq 0, 0                     ; __sgetrune and __sputrune: both NULL in the default table
%endif
    dd 0xfffd                   ; __invalid_rune

; Darwin ctype.h flags; the low byte is the numeric value for hex digits.
alpha   equ 0x00100
control equ 0x00200
digit   equ 0x00400
graph   equ 0x00800
lower   equ 0x01000
punct   equ 0x02000
space   equ 0x04000
upper   equ 0x08000
xdigit  equ 0x10000
blank   equ 0x20000
print   equ 0x40000

; __runetype[256]
%assign ch 0
%rep 256
    %if ch >= 0x80
        dd 0
    %elif ch = 9
        dd control | space | blank
    %elif ch >= 10 && ch <= 13
        dd control | space
    %elif ch < ' ' || ch = 0x7f
        dd control
    %elif ch = ' '
        dd space | blank | print
    %elif ch >= '0' && ch <= '9'
        dd digit | print | graph | xdigit | (ch - '0')
    %elif ch >= 'A' && ch <= 'F'
        dd upper | alpha | print | graph | xdigit | (ch - 'A' + 10)
    %elif ch >= 'G' && ch <= 'Z'
        dd upper | alpha | print | graph
    %elif ch >= 'a' && ch <= 'f'
        dd lower | alpha | print | graph | xdigit | (ch - 'a' + 10)
    %elif ch >= 'g' && ch <= 'z'
        dd lower | alpha | print | graph
    %else
        dd punct | print | graph
    %endif
    %assign ch ch+1
%endrep

; __maplower and __mapupper each preserve all bytes outside one ASCII range.
%macro case_map 3
    %assign ch 0
    %rep 256
        %if ch >= %1 && ch <= %2
            dd ch - %1 + %3
        %else
            dd ch
        %endif
        %assign ch ch+1
    %endrep
%endmacro
    case_map 'A', 'Z', 'a'
    case_map 'a', 'z', 'A'

%ifdef ARMV6
    times 3 dd 0, 0             ; _RuneRange: count and pointer
    dd 0, 0                     ; __variable, __variable_len (last field)
%else
    dd 0                        ; LP64 padding before the extended ranges
    times 3 dq 0, 0             ; _RuneRange: count (plus padding) and pointer
    dq 0                        ; __variable
    dd 0, 0                     ; __variable_len, __ncharclasses
    dq 0                        ; __charclasses
%endif
_DefaultRuneLocale.end:
%ifndef ARMV6
    times 4096-($-$$) db 0
%endif
