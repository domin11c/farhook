#ifndef FARHOOK_ARM_H
#define FARHOOK_ARM_H

#include "./relocate.h"

#if !defined(__arm__)
    #error farhook/arm.h is only for arm
#endif

#define ARM_LDR_INST 0xE51FF004u /* LDR PC, [PC, #-4] */

static void* farhook_arm_install(void* faddr, void* hfunc) {
    return farhook_install32(faddr, hfunc);
}

#endif // FARHOOK_ARM_H
