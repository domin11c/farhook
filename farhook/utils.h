#ifndef FARHOOK_UTILS_H
#define FARHOOK_UTILS_H

#include <sys/mman.h>
#include <stdint.h>

#if !defined(__arm__) && !defined(__aarch64__)
    #error farhook only support arm/arm64
#endif

#if !defined(NDEBUG)
    #if defined(__ANDROID__)
        #include <android/log.h>
        #define FH_LOG(...) ((void)__android_log_print(ANDROID_LOG_INFO, "FARHOOK", __VA_ARGS__))
    #else
        #include <stdio.h>
        #define FH_LOG(...) ((void)printf(__VA_ARGS__))
    #endif
#else
    #define FH_LOG(...) ((void)0)
#endif

#define __page_size__ 4096
#define __get_page_addr__(addr) (void*)((uintptr_t)addr & ~(__page_size__ - 1))
#define __make_rwx__(addr) mprotect(__get_page_addr__(addr), __page_size__, PROT_READ | PROT_WRITE | PROT_EXEC)

#define ARM_INST_SIZE   4
#define THUMB_INST_SIZE 2
#define ARM64_INST_SIZE 4

#endif // FARHOOK_UTILS_H