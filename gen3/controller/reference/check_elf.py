"""Check the linked STM32U585 reference image without running it."""

from dataclasses import dataclass
from pathlib import Path
import re
import struct
import subprocess
import sys


FLASH = 0x08000000
SRAM1 = 0x20000000
WINDOW = 64 * 1024


@dataclass(frozen=True)
class Section:
    size: int
    vma: int
    lma: int
    offset: int
    flags: str

    def fits(self, address: int, origin: int) -> bool:
        return self.size > 0 and origin <= address and address + self.size <= origin + WINDOW


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"STM32U585 reference ELF: {message}")


def check(elf: Path) -> None:
    layout = subprocess.check_output(["arm-none-eabi-objdump", "-h", str(elf)], text=True)
    rows = re.findall(
        r"^[ \t]*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+"
        r"([0-9a-f]+)\s+2\*\*\d+[^\n]*\n[ \t]+([^\n]+)",
        layout,
        re.MULTILINE,
    )
    sections = {
        name: Section(int(size, 16), int(vma, 16), int(lma, 16), int(offset, 16), flags)
        for name, size, vma, lma, offset, flags in rows
    }
    expected = {".isr_vector", ".text", ".data", ".bss"}
    allocated = {name for name, section in sections.items() if "ALLOC" in section.flags}
    require(allocated == expected, f"unexpected allocated sections {sorted(allocated)}")
    vector, text, data, bss = (sections[name] for name in (".isr_vector", ".text", ".data", ".bss"))

    require(vector.vma == vector.lma == FLASH and vector.fits(vector.vma, FLASH),
            "vector table is outside flash origin")
    alignment = max(128, 1 << (vector.size - 1).bit_length())
    require(vector.size >= 8 and vector.vma % alignment == 0, "invalid vector table size or alignment")
    require(text.vma == text.lma and text.fits(text.vma, FLASH) and text.vma >= vector.vma + vector.size,
            "code does not follow vectors in flash")
    require(data.fits(data.vma, SRAM1) and data.fits(data.lma, FLASH) and data.lma >= text.lma + text.size
            and "CONTENTS" in data.flags, ".data is missing its flash initializer or SRAM destination")
    require((data.vma | data.lma | data.size | bss.vma | bss.size) % 4 == 0,
            "vendor startup copies and clears whole 32-bit words")
    require(bss.fits(bss.vma, SRAM1) and bss.vma >= data.vma + data.size and "CONTENTS" not in bss.flags,
            ".bss must follow .data in SRAM without stored contents")

    table = subprocess.check_output(["arm-none-eabi-nm", "-P", "--defined-only", str(elf)], text=True)
    symbols = {fields[0]: int(fields[2], 16) for line in table.splitlines() if len(fields := line.split()) >= 3}
    boundaries = {
        "g_pfnVectors": vector.vma,
        "_sidata": data.lma,
        "_sdata": data.vma,
        "_edata": data.vma + data.size,
        "_sbss": bss.vma,
        "_ebss": bss.vma + bss.size,
        "_estack": SRAM1 + WINDOW,
    }
    for name, address in boundaries.items():
        require(symbols.get(name) == address, f"{name} does not match the reference layout")
    for name in ("Reset_Handler", "SystemInit", "__libc_init_array", "main"):
        require(name in symbols and text.vma <= (symbols[name] & ~1) < text.vma + text.size,
                f"{name} is missing from flash code")

    image = elf.read_bytes()
    require(len(image) >= 52 and image[:6] == b"\x7fELF\x01\x01", "expected a little-endian ELF32")
    elf_type, machine, _, entry = struct.unpack_from("<HHII", image, 16)
    require(elf_type == 2 and machine == 40, "expected a linked Arm executable")
    stack, reset = struct.unpack_from("<II", image, vector.offset)
    require(stack == symbols["_estack"] and stack % 8 == 0 and stack - symbols["_ebss"] >= 1024,
            "initial stack word is unaligned or overlaps RAM sections")
    require(reset == (symbols["Reset_Handler"] | 1) and entry == reset,
            "ELF entry and reset vector must identify the same Thumb handler")

    attributes = subprocess.check_output(["arm-none-eabi-readelf", "-A", str(elf)], text=True)
    require('Tag_CPU_name: "Cortex-M33"' in attributes and "Tag_CPU_arch: v8-M.mainline" in attributes,
            "expected Cortex-M33 Armv8-M Mainline attributes")

    print(f"Vectors {vector.vma:#010x} ({vector.size} bytes), reset {reset:#010x}, MSP {stack:#010x}")
    print(f".data {data.lma:#010x} -> {data.vma:#010x} ({data.size} bytes)")
    print(f".bss  {bss.vma:#010x} ({bss.size} bytes, no stored contents)")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
