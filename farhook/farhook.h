#ifndef FARHOOK_H
#define FARHOOK_H
#include "./utils.h"

#if defined(__arm__)
    #include "./arm.h"
    #include "./thumb.h"
#elif defined(__aarch64__)
    #include "./arm64.h"
#endif

static void farhook(void* faddr, void* hfunc, void** func) {
    #if defined(__arm__)
        void* ptr = ((uintptr_t)faddr & 1u)
            ? farhook_thumb_install(faddr, hfunc)
            : farhook_arm_install(faddr, hfunc);
        if (func) *func = ptr;
    #elif defined(__aarch64__)
        void* ptr = farhook_arm64_install(faddr, hfunc);
        if (func) *func = ptr;
    #else
        #error Farhook unsupported architecture
    #endif
}

#endif // FARHOOK_H
