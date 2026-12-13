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
@ Both are called instead of the game with its address in r11. The stack belongs to Nintendo's program.
    .global launcherArm7
    .align 2
launcherArm7:
    mov r10, sp
    ldr sp, =ARM7_STACK
    sub sp, sp, #8
    mov r0, sp
    ldr r2, =launcherMain
    mov lr, pc
    bx r2
    ldr r4, [sp]                @ New value of SCFG_EXT. r0: LAUNCHER_OK or something else
    adr r1, arm7Code
    adr r2, arm7CodeEnd
    ldr r12, =ARM7_MEM
    b startGame

    .global launcherArm9
launcherArm9:
    mov r10, sp
    adr r1, arm9Code
    adr r2, arm9CodeEnd
    ldr r12, =ARM9_MEM

startGame:                      @ r1-r2: Code, r12: Memory for it that always stays accessible
    mov r5, r12
1:  ldr r3, [r1], #4
    str r3, [r5], #4
    cmp r1, r2
    blo 1b
    mov sp, r10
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

    @ Only for testing: Show the result as a color for 1 second.
    adr r3, colors - 2
    add r3, r3, r0, lsl #1
    ldrh r3, [r3]
    mov r5, #0x05000000
    strh r3, [r5]
    mov r6, #0x04000000
    mov r3, #0x10000
    str r3, [r6]
    mov r7, #60
2:  ldrh r3, [r6, #6]           @ VCOUNT
    cmp r3, #192
    bne 2b
3:  ldrh r3, [r6, #6]
    cmp r3, #192
    beq 3b
    subs r7, r7, #1
    bne 2b
    mov r3, #0
    str r3, [r6]
    strh r3, [r5]

    ldr r3, [r1]
    bic r3, r3, #0x80000000
    cmp r0, #LAUNCHER_NO_KEYS
    bichi r3, r3, #0xC000
    str r3, [r1]
    send LAUNCHER_ARM9_DONE
    waitForOther 0
    send 0
    jumpToGame
colors:                         @ Green, yellow, blue, red
    .hword 0x03E0, 0x03FF, 0x7C00, 0x001F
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
