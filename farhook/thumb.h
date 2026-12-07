#ifndef FARHOOK_THUMB_H
#define FARHOOK_THUMB_H

#include "./relocate.h"

#if !defined(__arm__)
    #error farhook/thumb.h is only for arm
#endif

static void* farhook_thumb_install(void* faddr, void* hfunc) {
    return farhook_install32((void*)((uintptr_t)faddr | 1u), hfunc);
}

#endif // FARHOOK_THUMB_H
