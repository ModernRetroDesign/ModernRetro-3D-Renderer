# SPDX-License-Identifier: MIT
"""Build a Signal Relay fixture and keep its symbol map beside the ROM."""

import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import sys


def run(*args, directory):
    subprocess.run([str(arg) for arg in args], cwd=directory, check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("system", choices=("sms", "md", "snes", "gba", "snes-mode7"))
    parser.add_argument("sdk", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--digest", required=True)
    parser.add_argument("--llvm", type=Path)
    options = parser.parse_args()
    sources = Path(__file__).resolve().parent
    directory = options.output.resolve().parent / options.system
    directory.mkdir(parents=True, exist_ok=True)
    if options.system != "snes-mode7":
        run(sys.executable, sources / "console_tiles.py", options.system, directory, directory=directory)
    sdk = options.sdk.resolve()
    source = sources / f"{options.system}-demo" / "demo.asm"
    build = directory / options.output.name
    if options.system in ("sms", "md"):
        assembler = {"sms": "wla-z80.exe", "md": "wla-68000.exe"}[options.system]
        run(sdk / assembler, "-o", "signal.o", source, directory=directory)
        (directory / "link.txt").write_text("[objects]\nsignal.o\n", encoding="ascii")
        run(sdk / "wlalink.exe", "-S", "link.txt", build, directory=directory)
        symbols = build.with_suffix(".sym").read_text(encoding="ascii")
        address = {"sms": 0xC100, "md": 0xFF0100}[options.system]
        for label, offset in (("State", 0), ("Commit", 34)):
            if not re.search(rf"^0*{address + offset:x}\s+{label}$", symbols, re.I | re.M):
                raise ValueError(f"Unexpected linker symbol {label}")
    elif options.system in ("snes", "snes-mode7"):
        diagnostic = options.system == "snes-mode7"
        if diagnostic:
            source = sources / "snes-demo" / "mode7.asm"
        run(sdk / "ca65.exe", "-o", "signal.o", source, directory=directory)
        run(sdk / "ld65.exe", "-C", source.with_name("lorom.cfg"), "-m", "relay.map", "-Ln", "relay.sym",
            "-o", build, "signal.o", directory=directory)
        symbols = (directory / "relay.sym").read_text(encoding="ascii").splitlines()
        expected = {"al 008000 .Reset"} if diagnostic else {"al 000100 .State", "al 000122 .Commit", "al 000124 .StateEnd"}
        if not expected.issubset(symbols):
            raise ValueError("LoROM telemetry symbols changed")
    elif options.system == "gba":
        if options.llvm is None:
            raise ValueError("Supply the pinned LLVM binary directory for the GBA cartridge")
        llvm = options.llvm.resolve()
        common = ("--target=arm-none-eabi", "-mcpu=arm7tdmi", "-marm", "-ffreestanding",
                  "-fno-unwind-tables", "-fno-asynchronous-unwind-tables")
        run(llvm / "clang.exe", *common, "-c", source.with_name("start.S"), "-o", "header.o", directory=directory)
        run(llvm / "clang.exe", *common, "-O2", "-Wall", "-Wextra", "-Werror", "-c", source.with_suffix(".c"),
            "-o", "signal.o", directory=directory)
        run(llvm / "ld.lld.exe", "-T", source.with_name("cartridge.ld"), "-Map=relay.map",
            "-o", "relay.elf", "header.o", "signal.o", directory=directory)
        run(llvm / "llvm-objcopy.exe", "-O", "binary", "relay.elf", build, directory=directory)
        symbols = subprocess.check_output([str(llvm / "llvm-nm.exe"), "-n", "relay.elf"], cwd=directory, text=True)
        (directory / "relay.sym").write_text(symbols, encoding="ascii")
        for label, address in (("State", 0x02000100), ("Commit", 0x02000122), ("StateEnd", 0x02000124)):
            if not re.search(rf"^{address:08x}\s+[A-Za-z]\s+{label}$", symbols, re.I | re.M):
                raise ValueError(f"Unexpected ARM linker symbol {label}")
    data = build.read_bytes()
    if options.system == "md":
        checksum = sum(int.from_bytes(data[i:i + 2], "big") for i in range(0x200, len(data), 2)) & 0xffff
        data = data[:0x18e] + checksum.to_bytes(2, "big") + data[0x190:]
    elif options.system in ("snes", "snes-mode7"):
        checksum = sum(data) & 0xffff
        data = data[:0x7fdc] + (checksum ^ 0xffff).to_bytes(2, "little") + checksum.to_bytes(2, "little") + data[0x7fe0:]
    elif options.system == "gba":
        checksum = (-0x19 - sum(data[0xa0:0xbd])) & 255
        data = data[:0xbd] + bytes([checksum]) + data[0xbe:]
    digest = hashlib.sha256(data).hexdigest()
    if digest != options.digest:
        raise ValueError(f"{build.name} ROM SHA-256 is {digest}, expected {options.digest}")
    temporary = options.output.with_suffix(options.output.suffix + ".tmp")
    temporary.write_bytes(data)
    temporary.replace(options.output)


if __name__ == "__main__":
    main()
