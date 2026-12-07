# farhook

farhook is a small, header-only runtime detour library for ARM and ARM64 on Linux and Android. It redirects a function to your hook and provides a trampoline for calling the original.

## Usage

Copy the `farhook/` directory into your project and include `farhook/farhook.h`.

```cpp
#include "farhook/farhook.h"

static void* original = nullptr;

static int hook(int value) {
    return reinterpret_cast<int (*)(int)>(original)(value) + 1;
}

void install(void* target) {
    farhook(target, reinterpret_cast<void*>(hook), &original);
    // Check original != nullptr before using the detour.
}
```

The hook must match the target's signature and calling convention. On 32-bit ARM, pass function pointers with their Thumb bit intact; ARM/Thumb hooks can be mixed in either direction.

## Support

The 32-bit backend requires little-endian ARMv7 with Thumb-2. It relocates common prologues, literal loads, address calculations, and immediate branches. Unsupported prologues, including Thumb IT blocks and CBZ/CBNZ, fail without patching the target and set `original` to null. ARM64 retains its existing backend; PC-relative prologue relocation is not implemented there.

Install hooks while other threads cannot execute the target. Targets need enough entry bytes for the patch (8 bytes ARM; 8–12 bytes Thumb; 16 bytes ARM64). Installation requires writable code pages and executable mappings. Hooks last for the process lifetime; there is no uninstall API.

## Testing

```sh
python -m pip install -r tests/requirements.txt
python tests/test_arm.py
```

Tests cross-compile the installer and execute ARM/Thumb detours and original trampolines in Unicorn, including interworking, alignment, relocation, and failure cases.
