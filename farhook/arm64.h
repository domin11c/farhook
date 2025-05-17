#ifndef FARHOOK_ARM64_H
#define FARHOOK_ARM64_H

#include "./utils.h"
#include <stdlib.h>

#if !defined(__aarch64__)
    #error farhook/arm64.h is only for arm64
#endif

#define ARM64_LDR_INST 0x58000051 // LDR X16, [PC, #8]
#define ARM64_BR_INST 0xD61F0220 //  BR X16

void* farhook_arm64_install(void* faddr, void* hfunc) {
    // 4-BYTE LDR X16, [PC, #8]
    // 4-BYTE BR X16
    // 8-BYTE <HOOK_FUNCTION>
    // 4-BYTE INST1
    // 4-BYTE INST2
    // 4-BYTE INST3
    // 4-BYTE INST4
    // 4-BYTE LDR X16, [PC, #8]
    // 4-BYTE BR X16
    // 8-BYTE <FUNCTION>
    uint32_t* trampoline = (uint32_t*)malloc(ARM64_INST_SIZE * 12);
    uint32_t* origin = (uint32_t*)faddr;

    if (__make_rwx__((void*)trampoline) == -1) {
        FH_LOG("Failed to allocate memory for trampoline\n");
        return NULL;
    }

    if (__make_rwx__(faddr) == -1) {
        FH_LOG("Failed to change memory permission in target function\n");
        free(trampoline);
        return NULL;
    }

    // jump to hook function
    trampoline[0] = ARM64_LDR_INST;
    trampoline[1] = ARM64_BR_INST;
    *((uint64_t*)((uint8_t*)trampoline + 8)) = (uintptr_t)hfunc;

    // place stolen bytes
    trampoline[4] = origin[0];
    trampoline[5] = origin[1];
    trampoline[6] = origin[2];
    trampoline[7] = origin[3];

    // jump back with skip LDR, BR, ADDR 16-bytes
    trampoline[8] = ARM64_LDR_INST;
    trampoline[9] = ARM64_BR_INST;
    *((uint64_t*)((uint8_t*)trampoline + 40)) = (uintptr_t)faddr + 16;

    // place jump on target function to jump to trampoline
    origin[0] = ARM64_LDR_INST;
    origin[1] = ARM64_BR_INST;
    *((uint64_t*)((uint8_t*)origin + 8)) = (uintptr_t)trampoline;

    __builtin___clear_cache((char*)faddr, (char*)faddr + ARM64_INST_SIZE * 4);
    __builtin___clear_cache((char*)trampoline, (char*)trampoline + ARM64_INST_SIZE * 12);

    return (void*)&trampoline[4];
}

#endif // FARHOOK_ARM64_H