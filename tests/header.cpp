#include "farhook/farhook.h"

void check_header(void* target, void* hook, void** original) {
    farhook(target, hook, original);
}
