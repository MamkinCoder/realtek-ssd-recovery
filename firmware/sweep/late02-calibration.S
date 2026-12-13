.set noreorder
.set noat
.section .calibration,"ax",@progbits
jal calibrationTrial
.text
.globl calibrationTrial
.ent calibrationTrial
calibrationTrial:
lw $t0,76($sp)
lui $t1,0x7fff
ori $t1,$t1,0xffff
and $t2,$t0,$t1
lui $t3,0x12
ori $t3,$t3,0xb048
bne $t2,$t3,original
nop
lw $t4,276($sp)
and $t2,$t4,$t1
lui $t3,0x11
ori $t3,$t3,0xa2fc
bne $t2,$t3,original
nop
addiu $sp,$sp,-40
sw $t0,20($sp)
sw $t4,24($sp)
li $t0,607
sw $t0,28($sp)
addiu $t0,$sp,20
sw $t0,16($sp)
andi $a0,$s0,255
move $a1,$s2
lui $a2,0x8020
lbu $a2,0x6135($a2)
jal captureBanks
move $a3,$s3
j setupDone
addiu $sp,$sp,40
original:
j stockLog
nop
.end calibrationTrial

.balign 4
.globl settings
settings:
.incbin "order.bin"
