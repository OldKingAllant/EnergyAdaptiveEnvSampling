.syntax unified
.cpu cortex-m0
.fpu softvfp

.text
.extern fallback 

.equ sp_value, 0x20006000

.global trampoline
trampoline:
.type trampoline, %function 
    LDR R0, =sp_value
    MOV SP, R0
    LDR R0, =fallback
    BX R0
.end