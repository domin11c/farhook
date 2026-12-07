"""Compile the actual installer and execute its patches/trampolines on ARMv7.

Run: python -m pip install -r tests/requirements.txt
     python tests/test_arm.py
No ARM host, Android SDK, or privileged memory operations are required.
"""
from pathlib import Path
import struct
import subprocess
import sys
import unittest

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
    UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7,
    UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11,
    UC_ARM_REG_R12, UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC,
)

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build"
ELF = BUILD / "arm.elf"
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
        UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7,
        UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11,
        UC_ARM_REG_R12]
STOP = 0x900000


def compile_tests():
    BUILD.mkdir(exist_ok=True)
    subprocess.run([
        sys.executable, "-m", "ziglang", "cc", "-target", "arm-freestanding-eabi",
        "-mcpu=cortex_a15", "-marm", "-ffreestanding", "-fno-builtin", "-nostdlib",
        "-O1", "-DNDEBUG", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
        "-Itests/include", "-I.", "tests/runtime.c", "tests/fixtures.S",
        "-Wl,-T,tests/layout.ld", "-Wl,-e,install", "-Wl,--no-gc-sections",
        "-o", str(ELF),
    ], cwd=ROOT, check=True)


def check_headers():
    for target, mode in [("arm-linux-gnueabihf", "-marm"),
                         ("arm-linux-gnueabihf", "-mthumb"),
                         ("aarch64-linux-gnu", None)]:
        for language in ["c", "c++"]:
            command = [sys.executable, "-m", "ziglang", "cc", "-target", target,
                       "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                       "-I.", "-x", language, "-c", "tests/header.cpp", "-o",
                       str(BUILD / f"header-{target}-{mode}-{language}.o")]
            if language == "c++":
                command += ["-std=c++11"]
            if mode:
                command += [mode, "-mcpu=cortex_a15"]
            subprocess.run(command, cwd=ROOT, check=True)


class Machine:
    def __init__(self):
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        with ELF.open("rb") as stream:
            elf = ELFFile(stream)
            segments = [s for s in elf.iter_segments() if s["p_type"] == "PT_LOAD"]
            pages = set()
            for segment in segments:
                start = segment["p_vaddr"] & ~4095
                end = (segment["p_vaddr"] + segment["p_memsz"] + 4095) & ~4095
                pages.update(range(start, end, 4096))
            for page in sorted(pages):
                self.uc.mem_map(page, 4096)
            for segment in segments:
                self.uc.mem_write(segment["p_vaddr"], segment.data())
            self.symbols = {s.name: s["st_value"] for s in
                            elf.get_section_by_name(".symtab").iter_symbols()}
        self.uc.mem_map(0x400000, 0x8000)
        self.uc.mem_map(0x800000, 0x10000)
        self.uc.mem_map(STOP, 4096)

    def get(self, name):
        return struct.unpack("<I", self.uc.mem_read(self.symbols[name], 4))[0]

    def put(self, name, value):
        self.uc.mem_write(self.symbols[name], struct.pack("<I", value))

    def call(self, address, *args):
        if isinstance(address, str):
            address = self.symbols[address]
        for i, reg in enumerate(REGS):
            self.uc.reg_write(reg, args[i] if i < len(args) else 0x12340000 + i)
        self.uc.reg_write(UC_ARM_REG_SP, 0x80F000)
        self.uc.reg_write(UC_ARM_REG_LR, STOP | 1)
        self.uc.emu_start(address, STOP, count=100000)
        assert self.uc.reg_read(UC_ARM_REG_PC) == STOP, "execution did not return"
        assert self.uc.reg_read(UC_ARM_REG_SP) == 0x80F000, "stack was not restored"
        for i in range(4, 12):
            assert self.uc.reg_read(REGS[i]) == 0x12340000 + i, f"r{i} was clobbered"
        return self.uc.reg_read(UC_ARM_REG_R0)


class Detours(unittest.TestCase):
    def check_detour(self, target, hook, value=5):
        machine = Machine()
        source = machine.symbols[target]
        expected = machine.call(source, value)
        original = machine.call("install", source, machine.symbols[hook])
        self.assertNotEqual(original, 0, target)
        self.assertEqual(original & 1, source & 1, "original ISA bit")
        self.assertEqual(machine.call(original, value), expected, "callable original")
        self.assertEqual(machine.call(source, value), expected + 100, "detour round trip")
        self.assertEqual(machine.get("cache_calls"), 2)
        return machine

    def test_interworking_and_relocation(self):
        targets = [
            "arm_simple", "arm_literal", "arm_adr", "arm_branch", "arm_internal",
            "arm_cond", "arm_call", "arm_exchange", "arm_literal_negative", "arm_adr_negative",
            "thumb_simple", "thumb_halfword", "thumb_wide", "thumb_split", "thumb_halfword_split",
            "thumb_literal", "thumb_literal_halfword", "thumb_literal_negative", "thumb_adr_negative",
            "thumb_literal_wide", "thumb_adr", "thumb_adr_wide", "thumb_branch",
            "thumb_internal", "thumb_cond", "thumb_cond_wide", "thumb_branch_wide",
            "thumb_call", "thumb_exchange",
        ]
        for target in targets:
            for hook in ["hook_arm", "hook_thumb"]:
                for value in [0, 5]:
                    with self.subTest(target=target, hook=hook, value=value):
                        self.check_detour(target, hook, value)

    def test_live_literals(self):
        for target in ["arm_literal", "thumb_literal", "thumb_literal_wide"]:
            with self.subTest(target=target):
                machine = self.check_detour(target, "hook_thumb")
                source = machine.symbols[target] & ~1
                # Fixture's literal is the first word with value three.
                code = bytes(machine.uc.mem_read(source, 32))
                offset = code.index(struct.pack("<I", 3))
                machine.uc.mem_write(source + offset, struct.pack("<I", 9))
                self.assertEqual(machine.call(machine.get("original_slot"), 5), 14)

    def test_page_boundaries_and_page_sizes(self):
        for thumb, offset in [(False, 0xFFC), (True, 0xFFA), (True, 0xFFC)]:
            for page_size in [4096, 16384]:
                with self.subTest(thumb=thumb, offset=offset, page_size=page_size):
                    machine = Machine()
                    fixture = "thumb_halfword" if thumb else "arm_simple"
                    code = machine.uc.mem_read(machine.symbols[fixture] & ~1, 16)
                    source = 0x403000 + offset
                    machine.uc.mem_write(source, bytes(code))
                    machine.put("test_page_size", page_size)
                    expected = machine.call(source | thumb, 5)
                    original = machine.call("install", source | thumb, machine.symbols["hook_arm"])
                    self.assertNotEqual(original, 0)
                    self.assertEqual(machine.call(source | thumb, 5), expected + 100)
                    start = machine.get("protected_start")
                    length = machine.get("protected_length")
                    self.assertEqual(start % page_size, 0)
                    self.assertLessEqual(start, source)
                    self.assertGreaterEqual(start + length, source + (10 if offset & 2 else 8))

    def test_unsupported_prologue_does_not_patch(self):
        for target in ["thumb_it", "thumb_cbz", "arm_bad_pc", "arm_bad_literal",
                       "thumb_bad_pc", "thumb_bad_literal", "thumb_bad_branch", "thumb_bad_table"]:
            machine = Machine()
            source = machine.symbols[target]
            before = bytes(machine.uc.mem_read(source & ~1, 16))
            self.assertEqual(machine.call("install", source, machine.symbols["hook_arm"]), 0)
            self.assertEqual(bytes(machine.uc.mem_read(source & ~1, 16)), before)
            self.assertEqual(machine.get("unmaps"), 1)
            self.assertEqual(machine.get("protect_calls"), 0)

    def test_failures_do_not_patch(self):
        for failure, value in [("fail_mmap", 1), ("fail_protect", 1), ("fail_protect", 2),
                               ("test_page_size", 0)]:
            with self.subTest(failure=failure, value=value):
                machine = Machine()
                source = machine.symbols["arm_simple"]
                before = bytes(machine.uc.mem_read(source, 16))
                machine.put(failure, value)
                self.assertEqual(machine.call("install", source, machine.symbols["hook_arm"]), 0)
                self.assertEqual(bytes(machine.uc.mem_read(source, 16)), before)
                self.assertEqual(machine.get("unmaps"), int(failure != "fail_mmap"))

    def test_invalid_addresses(self):
        machine = Machine()
        source = machine.symbols["arm_simple"]
        hook = machine.symbols["hook_arm"]
        for target, detour in [(0, hook), (source, 0), (source + 2, hook), (source, hook + 2)]:
            self.assertEqual(machine.call("install", target, detour), 0)
        self.assertEqual(machine.get("protect_calls"), 0)


if __name__ == "__main__":
    compile_tests()
    check_headers()
    unittest.main(verbosity=2)
