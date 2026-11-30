#!/usr/bin/env python3
"""Stage a Tension Editor folder that opens from a double-click."""

from __future__ import annotations

import argparse
import os
import shutil
import stat
import subprocess
import sys
from pathlib import Path

WINDOWS_GUI_SUBSYSTEM = 2

# Libraries that belong to a Windows 10 or later install. vulkan-1.dll is absent
# on purpose: the editor folder carries the loader next to the executable.
SYSTEM_DLLS = {
    "advapi32.dll",
    "avrt.dll",
    "bcrypt.dll",
    "cfgmgr32.dll",
    "combase.dll",
    "comdlg32.dll",
    "crypt32.dll",
    "dwmapi.dll",
    "gdi32.dll",
    "hid.dll",
    "imm32.dll",
    "iphlpapi.dll",
    "kernel32.dll",
    "kernelbase.dll",
    "mmdevapi.dll",
    "msvcrt.dll",
    "normaliz.dll",
    "nsi.dll",
    "ntdll.dll",
    "ole32.dll",
    "oleacc.dll",
    "oleaut32.dll",
    "opengl32.dll",
    "powrprof.dll",
    "propsys.dll",
    "rpcrt4.dll",
    "sechost.dll",
    "setupapi.dll",
    "shell32.dll",
    "shlwapi.dll",
    "ucrtbase.dll",
    "user32.dll",
    "userenv.dll",
    "uuid.dll",
    "uxtheme.dll",
    "version.dll",
    "winmm.dll",
    "ws2_32.dll",
    "wsock32.dll",
}

# The system C library stays on the host. Everything else the editor loads is copied.
GLIBC_SONAMES = {
    "ld-linux-x86-64.so.2",
    "libc.so.6",
    "libdl.so.2",
    "libm.so.6",
    "libpthread.so.0",
    "libresolv.so.2",
    "librt.so.1",
    "libutil.so.1",
}

DESKTOP_ENTRY = """[Desktop Entry]
Type=Application
Version=1.0
Name=Tension Editor
Comment=Tension editor
Exec=sh -c 'exec "$(dirname "$1")/TensionEditor"' sh %k
Terminal=false
Categories=Graphics;Development;
"""


def read_u16(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset : offset + 2], "little")


def read_u32(data: bytes, offset: int) -> int:
    return int.from_bytes(data[offset : offset + 4], "little")


def pe_image(path: Path) -> tuple[bytes, int]:
    data = path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise SystemExit(f"{path} is not a Windows executable")
    pe_offset = read_u32(data, 0x3C)
    if pe_offset + 24 > len(data) or data[pe_offset : pe_offset + 4] != b"PE\0\0":
        raise SystemExit(f"{path} has no PE header")
    return data, pe_offset


def pe_subsystem(path: Path) -> int:
    data, pe_offset = pe_image(path)
    return read_u16(data, pe_offset + 24 + 68)


def rva_to_offset(sections: list[tuple[int, int, int, int]], rva: int) -> int:
    for virtual_address, virtual_size, raw_pointer, raw_size in sections:
        span = max(virtual_size, raw_size)
        if virtual_address <= rva < virtual_address + span:
            return raw_pointer + (rva - virtual_address)
    raise SystemExit(f"Import RVA {rva:#x} is outside the executable sections")


def pe_imports(path: Path) -> list[str]:
    data, pe_offset = pe_image(path)
    number_of_sections = read_u16(data, pe_offset + 6)
    size_of_optional = read_u16(data, pe_offset + 20)
    optional = pe_offset + 24
    magic = read_u16(data, optional)
    if magic == 0x20B:
        import_directory = optional + 120
    elif magic == 0x10B:
        import_directory = optional + 104
    else:
        raise SystemExit(f"{path} has an unknown PE magic {magic:#x}")

    import_rva = read_u32(data, import_directory)
    if import_rva == 0:
        return []

    section_table = optional + size_of_optional
    sections: list[tuple[int, int, int, int]] = []
    for index in range(number_of_sections):
        entry = section_table + index * 40
        sections.append(
            (
                read_u32(data, entry + 12),
                read_u32(data, entry + 8),
                read_u32(data, entry + 20),
                read_u32(data, entry + 16),
            )
        )

    names: list[str] = []
    cursor = rva_to_offset(sections, import_rva)
    while True:
        name_rva = read_u32(data, cursor + 12)
        if read_u32(data, cursor) == 0 and name_rva == 0 and read_u32(data, cursor + 16) == 0:
            break
        name_offset = rva_to_offset(sections, name_rva)
        end = data.index(b"\0", name_offset)
        names.append(data[name_offset:end].decode("ascii"))
        cursor += 20
    return names


def is_system_dll(name: str) -> bool:
    lowered = name.lower()
    return lowered in SYSTEM_DLLS or lowered.startswith("api-ms-win-") or lowered.startswith("ext-ms-win-")


def find_vulkan_loader(explicit: Path | None) -> Path:
    if explicit is not None:
        if not explicit.is_file():
            raise SystemExit(f"Vulkan loader not found: {explicit}")
        return explicit

    candidates: list[Path] = []
    sdk = os.environ.get("VULKAN_SDK")
    if sdk:
        root = Path(sdk)
        candidates.extend(
            [
                root / "runtime" / "x64" / "vulkan-1.dll",
                root / "Runtime" / "x64" / "vulkan-1.dll",
                root / "Bin" / "vulkan-1.dll",
                root / "bin" / "vulkan-1.dll",
                root / "vulkan-1.dll",
            ]
        )
    vulkan_root = Path(r"C:\VulkanSDK")
    if vulkan_root.is_dir():
        candidates.extend(sorted(vulkan_root.glob("*/runtime/x64/vulkan-1.dll")))
        candidates.extend(sorted(vulkan_root.glob("*/Bin/vulkan-1.dll")))
    located = shutil.which("vulkan-1.dll")
    if located:
        candidates.append(Path(located))

    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise SystemExit("vulkan-1.dll was not found. Set VULKAN_SDK to a Vulkan SDK that contains the x64 loader.")


def require_local_dlls(directory: Path) -> None:
    for binary in sorted(directory.glob("*.exe")) + sorted(directory.glob("*.dll")):
        missing = [name for name in pe_imports(binary) if not is_system_dll(name) and not (directory / name).is_file()]
        if missing:
            joined = ", ".join(missing)
            raise SystemExit(f"{binary.name} needs these DLLs beside it: {joined}")


def stage_windows(executable: Path, destination: Path, vulkan_loader: Path | None) -> None:
    subsystem = pe_subsystem(executable)
    if subsystem != WINDOWS_GUI_SUBSYSTEM:
        raise SystemExit(
            f"{executable} subsystem is {subsystem}, expected the Windows GUI subsystem ({WINDOWS_GUI_SUBSYSTEM})"
        )
    shutil.copy2(executable, destination / executable.name)
    shutil.copy2(find_vulkan_loader(vulkan_loader), destination / "vulkan-1.dll")
    require_local_dlls(destination)


def parse_ldd(binary: Path) -> list[tuple[str, Path]]:
    completed = subprocess.run(["ldd", str(binary)], check=True, capture_output=True, text=True)
    libraries: list[tuple[str, Path]] = []
    for line in completed.stdout.splitlines():
        if "=>" not in line:
            continue
        soname, remainder = line.split("=>", 1)
        soname = soname.strip()
        remainder = remainder.strip()
        if remainder.startswith("not found"):
            raise SystemExit(f"{binary} is missing shared library {soname}")
        path_text = remainder.split()[0]
        if not path_text.startswith("/"):
            continue
        libraries.append((soname, Path(path_text)))
    return libraries


def set_rpath(binary: Path, rpath: str) -> None:
    subprocess.run(["patchelf", "--set-rpath", rpath, str(binary)], check=True)


def stage_linux(executable: Path, destination: Path) -> None:
    staged = destination / executable.name
    shutil.copy2(executable, staged)
    lib_dir = destination / "lib"
    lib_dir.mkdir()

    pending = [staged]
    seen: set[str] = set()
    while pending:
        current = pending.pop()
        for soname, source in parse_ldd(current):
            if soname in GLIBC_SONAMES or soname in seen:
                continue
            seen.add(soname)
            copied = lib_dir / soname
            shutil.copy2(source, copied)
            pending.append(copied)

    set_rpath(staged, "$ORIGIN/lib")
    for library in lib_dir.iterdir():
        if library.is_file():
            set_rpath(library, "$ORIGIN")

    desktop = destination / "TensionEditor.desktop"
    desktop.write_text(DESKTOP_ENTRY, encoding="utf-8", newline="\n")
    if "Terminal=false" not in desktop.read_text(encoding="utf-8"):
        raise SystemExit("TensionEditor.desktop does not launch without a terminal")
    desktop.chmod(desktop.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    staged.chmod(staged.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)


def smoke_headless(executable: Path) -> None:
    executable = executable.resolve()
    completed = subprocess.run(
        [str(executable), "--headless", "--frames", "1"],
        cwd=executable.parent,
        timeout=120,
        check=False,
    )
    if completed.returncode != 0:
        raise SystemExit(f"{executable.name} --headless --frames 1 exited {completed.returncode}")
    log_path = executable.parent / f"{executable.stem}.log"
    log_path.unlink(missing_ok=True)


def stage(executable: Path, destination: Path, vulkan_loader: Path | None) -> None:
    executable = executable.resolve()
    destination = destination.resolve()
    if destination.exists():
        shutil.rmtree(destination)
    destination.mkdir(parents=True)

    if sys.platform == "win32":
        stage_windows(executable, destination, vulkan_loader)
        smoke_headless(destination / executable.name)
        return

    if sys.platform.startswith("linux"):
        stage_linux(executable, destination)
        smoke_headless(destination / executable.name)
        return

    raise SystemExit(f"No editor package is defined for {sys.platform}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Stage a double-click Tension Editor folder.")
    parser.add_argument("--executable", required=True, type=Path)
    parser.add_argument("--destination", required=True, type=Path)
    parser.add_argument("--vulkan-loader", type=Path)
    args = parser.parse_args()
    if not args.executable.is_file():
        raise SystemExit(f"Editor executable not found: {args.executable}")
    stage(args.executable, args.destination, args.vulkan_loader)


if __name__ == "__main__":
    main()
