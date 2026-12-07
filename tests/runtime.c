/* Freestanding shim: execute the real installer in Unicorn without a target
 * OS. Syscall failures and page sizes are controlled by each regression. */
#include "farhook/farhook.h"

unsigned char arena[4096] __attribute__((aligned(4096)));
void* original_slot;
int fail_mmap, fail_protect, unmaps, protect_calls, cache_calls;
long test_page_size = 4096;
uintptr_t protected_start;
size_t protected_length;

void* memcpy(void* dst, const void* src, size_t n) {
    unsigned char* d = dst;
    const unsigned char* s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void* mmap(void* addr, size_t size, int prot, int flags, int fd, long offset) {
    (void)addr; (void)size; (void)prot; (void)flags; (void)fd; (void)offset;
    return fail_mmap ? MAP_FAILED : arena;
}

int mprotect(void* addr, size_t size, int prot) {
    (void)prot;
    protected_start = (uintptr_t)addr;
    protected_length = size;
    ++protect_calls;
    return fail_protect == protect_calls ? -1 : 0;
}

int munmap(void* addr, size_t size) {
    (void)addr; (void)size;
    ++unmaps;
    return 0;
}

long sysconf(int name) { (void)name; return test_page_size; }
void __clear_cache(void* start, void* end) { (void)start; (void)end; ++cache_calls; }

void* install(void* target, void* hook) {
    void* original = (void*)0xdeadbeef;
    farhook(target, hook, &original);
    original_slot = original;
    return original;
}
