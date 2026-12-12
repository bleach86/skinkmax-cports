# SPDX-License-Identifier: BSD-2-Clause
#
# Skink Max's OpenSBI platform (user/opensbi-skinkmax).

PLATFORM_RISCV_XLEN = 64
PLATFORM_RISCV_ABI = lp64d
PLATFORM_RISCV_ISA = rv64imafdc_zicsr_zifencei
PLATFORM_RISCV_CODE_MODEL = medany

platform-objs-y += platform.o console.o

# The CPU starts at the bottom of RAM, where the boot loader puts
# SKINKMAX.BIN: OpenSBI, then the kernel 2M up (base-skinkmax's kernel.d
# hook puts it there). The device tree is built in (FW_FDT_PATH) and copied
# 34M up for the kernel.
FW_TEXT_START = 0x80000000
FW_JUMP = y
FW_JUMP_OFFSET = 0x200000
FW_JUMP_FDT_OFFSET = 0x2200000
