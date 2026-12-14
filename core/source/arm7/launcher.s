@ SPDX-License-Identifier: GPL-3.0-or-later
@ Start without nds-bootstrap, see include/remote_input_twl.h.
#include "launcher.h"

    .cpu arm7tdmi
    .arm

#define IPCSYNC     0x04000180
#define ARM7_STACK  0x0DFFE000
#define ARM7_MEM    0x0380F600 @ Nintendo's last code was at both. DS games don't expect anything there.
#define ARM9_MEM    0x023FEE00

@ Runs where the file was loaded, before Nintendo's code. No stack yet. Must be near the header because of the adr.
    .section .boot, "ax", %progbits
    .global launcherBoot
launcherBoot:
    mov r12, #0x04000000
    str r12, [r12, #0x208]      @ No interrupts.

    adr r0, launcherBoot
    ldr r1, =launcherBoot
    ldr r2, =__run_start__
    sub r1, r1, r2
    sub r0, r0, r1              @ The program in the file
    ldr r3, [r0, #-12]          @ coreSize
    ldr r4, [r0, #-8]           @ firmwareSize
    add r3, r2, r3
1:  ldr r1, [r0], #4
    str r1, [r2], #4
    cmp r2, r3
    blo 1b
    ldr r3, =__run_end__
    mov r1, #0
2:  cmp r2, r3
    strlo r1, [r2], #4
    blo 2b

    ldr sp, =ARM7_STACK
    mov r1, r4
    ldr r2, =launcherInstall
    mov lr, pc
    bx r2

    mov r12, #0x04000000        @ The replaced instruction.
    ldr pc, =0x02280204
    .pool

    .text
@ Both are called instead of the game. The stack belongs to Nintendo's program. It also sets:
@ r6:  Value for SCFG_EXT with bit 15 cleared and bit 14 not yet.
@ r10: Bit 31: Don't write SCFG_EXT.
@ r11: Address of the game.
    .global launcherArm7
    .align 2
launcherArm7:
    mov r9, sp
    ldr sp, =ARM7_STACK
    sub sp, sp, #8
    mov r0, sp
    mov r1, r6
    mov r2, r10
    ldr r3, =launcherMain
    mov lr, pc
    bx r3
    ldr r4, [sp]                @ New value of SCFG_EXT. r0: LAUNCHER_OK or LAUNCHER_FAILED
    adr r1, arm7Code
    adr r2, arm7CodeEnd
    ldr r12, =ARM7_MEM
    b startGame

@ The game jumps here after it has loaded itself again.
    .global launcherReset
launcherReset:
    mov r10, sp
    ldr sp, =ARM7_STACK
    ldr r2, =launcherRestart
    mov lr, pc
    bx r2
    mov sp, r10
    mov r12, r0
    mov lr, r0
    mov r0, #0
    mov r1, #0
    mov r2, #0
    mov r3, #0
    bx r12
    .pool

    .global launcherArm9
launcherArm9:
    mov r9, sp
    adr r1, arm9Code
    adr r2, arm9CodeEnd
    ldr r12, =ARM9_MEM

startGame:                      @ r1-r2: Code, r12: Memory for it that always stays accessible
    mov r5, r12
1:  ldr r3, [r1], #4
    str r3, [r5], #4
    cmp r1, r2
    blo 1b
    mov sp, r9
    mov lr, r11
    ldr r1, =0x04004008         @ SCFG_EXT
    ldr r2, =IPCSYNC            @ 0 on both sides
    bx r12
    .pool

.macro waitForOther value
1:  ldrh r3, [r2]
    and r3, r3, #15
    cmp r3, #\value
    bne 1b
.endm

.macro send value
    mov r3, #\value << 8
    strh r3, [r2]
.endm

.macro jumpToGame
    mov r0, #0
    mov r1, #0
    mov r2, #0
    mov r3, #0
    mov r4, #0
    mov r5, #0
    mov r6, #0
    mov r7, #0
    mov r8, #0
    mov r9, #0
    mov r10, #0
    mov r11, #0
    mov r12, #0
    bx lr
.endm

@ The ARM9 decides for both processors how much memory there is. Nobody may use ours while it turns it off. Also, the
@ ARM9 stands still if the ARM7 waits in the memory that both use.
arm7Code:
    mov r0, r0, lsl #8
    strh r0, [r2]
    waitForOther LAUNCHER_ARM9_DONE
    str r4, [r1]
    send 0
    waitForOther 0
    jumpToGame
arm7CodeEnd:

arm9Code:
1:  ldrh r0, [r2]
    ands r0, r0, #15
    beq 1b

    cmp r0, #LAUNCHER_OK
    orreq r3, r6, #0xC000
    biceq r3, r3, #0x80000000
    beq 2f
    bic r3, r6, #0xC000         @ Like without us.
    tst r10, #0x80000000
    bne 3f
2:  str r3, [r1]
3:
    send LAUNCHER_ARM9_DONE
    waitForOther 0
    send 0
    jumpToGame
arm9CodeEnd:

@ Replaces the end of the game's function for X and Y if it is Thumb code.
    .thumb
    .global launcherKeysThumb
    .thumb_func
    .align 2
launcherKeysThumb:
    ldr r3, =launcherNewKeys
    ldr r3, [r3]
    bl 1f
    .global launcherKeysThumbPop
launcherKeysThumbPop:
    pop {r4}                    @ Filled in by launcher.c, depends on the game.
    pop {r3}
1:  bx r3
    .pool
