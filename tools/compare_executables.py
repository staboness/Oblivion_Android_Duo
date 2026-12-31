#!/usr/bin/env python3
"""Compare two locally owned 32-bit Oblivion executables without changing either.

Requires pefile (also used by check_imports.py). Matching sections are evidence
for compatibility with the recompiler, not proof: runtime testing is required.
"""
import argparse
import hashlib
from pathlib import Path

import pefile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inspect(path):
    pe = pefile.PE(str(path))
    if pe.FILE_HEADER.Machine != 0x14C or pe.OPTIONAL_HEADER.Magic != 0x10B:
        raise ValueError(f"{path}: expected an x86 PE32 executable")
    base = pe.OPTIONAL_HEADER.ImageBase
    sections = {}
    for section in pe.sections:
        name = section.Name.rstrip(b"\0").decode("ascii", errors="replace")
        # Compare bytes loaded at their original virtual addresses, not raw padding.
        size = section.Misc_VirtualSize or section.SizeOfRawData
        data = section.get_data()[:size].ljust(size, b"\0")
        sections[name] = (base + section.VirtualAddress, size, digest(data), section.Characteristics)
    imports = {
        (entry.dll.lower(), item.name or item.ordinal, item.address)
        for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", [])
        for item in entry.imports
    }
    print(f"{path.name}: SHA-1 {hashlib.sha1(path.read_bytes()).hexdigest()}")
    entry = base + pe.OPTIONAL_HEADER.AddressOfEntryPoint
    large = bool(pe.FILE_HEADER.Characteristics & 0x20)
    print(f"  ImageBase {base:#010x}  entry {entry:#010x}  LargeAddressAware {large}")
    pe.close()
    return base, entry, large, sections, imports


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="known working Steam EXE")
    parser.add_argument("candidate", type=Path, help="GOG or another edition EXE")
    args = parser.parse_args()
    base_a, entry_a, large_a, a, imports_a = inspect(args.reference)
    base_b, entry_b, large_b, b, imports_b = inspect(args.candidate)
    print(f"Image base {'MATCH' if base_a == base_b else 'DIFFERENT'}")
    print(f"Entry point {'MATCH' if entry_a == entry_b else 'DIFFERENT'}")
    print(f"LargeAddressAware {'MATCH' if large_a == large_b else 'DIFFERENT'}")
    for name in sorted(a.keys() | b.keys()):
        old, new = a.get(name), b.get(name)
        if old is None or new is None:
            print(f"{name:10} {'candidate only' if old is None else 'reference only'}")
            continue
        print(f"{name:10} VA {old[0]:#010x} -> {new[0]:#010x}; "
              f"size {old[1]:#x} -> {new[1]:#x}; "
              f"mapped bytes {'MATCH' if old[2] == new[2] else 'DIFFERENT'}  "
              f"flags {'MATCH' if old[3] == new[3] else 'DIFFERENT'}")
    print(f"Import/IAT entries: {len(imports_a & imports_b)} match; "
          f"{len(imports_a - imports_b)} reference only; {len(imports_b - imports_a)} candidate only")
    print("Diagnostic only. Do not allowlist an executable until the recompiled "
          "runtime and Duo hooks have passed regression tests.")


if __name__ == "__main__":
    main()
