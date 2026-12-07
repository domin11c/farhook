#ifndef FARHOOK_UTILS_H
#define FARHOOK_UTILS_H

#include <sys/mman.h>
#include <stdint.h>
#include <stddef.h>
#include <unistd.h>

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

static int farhook_make_rwx(void* addr, size_t length) {
    long page_size = sysconf(_SC_PAGESIZE);
    uintptr_t start = (uintptr_t)addr;
    uintptr_t end = start + length;
    if (!addr || !length || end < start || page_size <= 0) return -1;
    start -= start % (uintptr_t)page_size;
    return mprotect((void*)start, end - start,
                    PROT_READ | PROT_WRITE | PROT_EXEC);
}

#define __make_rwx__(addr) farhook_make_rwx((addr), 1)

#define ARM_INST_SIZE   4
#define THUMB_INST_SIZE 2
#define ARM64_INST_SIZE 4

#endif // FARHOOK_UTILS_H
