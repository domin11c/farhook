#ifndef FARHOOK_ARM_H
#define FARHOOK_ARM_H

#include "./utils.h"
#include <stdlib.h>

#if !defined(__arm__)
    #error farhook/arm.h is only for arm
#endif

#define ARM_LDR_INST 0xE51FF004 // LDR PC, [PC, #-4]

void* farhook_arm_install(void* faddr, void* hfunc) {
    // 4-BYTE LDR PC, [PC, #-4]
    // 4-BYTE <HOOK_FUNCTION>
    // 4-BYTE INST1
    // 4-BYTE INST2
    // 4-BYTE LDR PC, [PC, #-4]
    // 4-BYTE <FUNCTION>
    uint32_t* trampoline = (uint32_t*)malloc(ARM_INST_SIZE * 6);
    uint32_t* origin = (uint32_t*)faddr;

    if (__make_rwx__((void*)trampoline) == -1) {
        FH_LOG("Failed to allocate memory for trampoline\n");
        return NULL;
    }

    if (__make_rwx__((void*)faddr) == -1) {
        FH_LOG("Failed to change memory permission in target function\n");
        free(trampoline);
        return NULL;
    }

    trampoline[0] = ARM_LDR_INST;
    trampoline[1] = (uintptr_t)hfunc;
    trampoline[2] = origin[0];
    trampoline[3] = origin[1];
    trampoline[4] = ARM_LDR_INST;
    trampoline[5] = (uintptr_t)((uint8_t*)faddr + 8); // skip LDR, ADDR aka 8-bytes

    // writing jump to trampoline
    origin[0] = ARM_LDR_INST;
    origin[1] = (uintptr_t)trampoline;

    __builtin___clear_cache((char*)faddr, (char*)faddr + ARM_INST_SIZE * 2);
    __builtin___clear_cache((char*)trampoline, (char*)trampoline + ARM_INST_SIZE * 6);

    return (void*)&trampoline[2];
}

#endif // FARHOOK_ARM_H