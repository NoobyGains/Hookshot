#!/usr/bin/env python3
"""Stage a newly built Vulkan renderer beside a game folder without touching the running file.

While the game runs on Windows, hookshot_vk.dll is mapped into the process and locked, so a build cannot write over it.
This script checks that the built renderer and the game folder's executable agree on MKWVK_API_VERSION (and on Linux that
every symbol the .so needs from the executable is exported by it), copies the renderer into the game folder through a
temporary file, and renames it atomically to hookshot_vk.dll.next (hookshot_vk.so.next on Linux). With HOS_DEV_DLL_SWAP=1
in the game's environment (or hookshot_env.txt), the next start moves .next over the renderer before LoadLibraryA and
keeps the previous file as .prev.

    python -I scripts/stage_renderer.py <built hookshot_vk.dll|.so> <game folder>
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAMES = ("hookshot_vk.dll", "hookshot_vk.so")
EXES = ("hookshot.exe", "hookshot")

# Both host/rx_backend.c and gpu/vk/vk_main.cpp format the version into their log strings next to "mkwvk_init", and both
# build their table with MKWVK_API_VERSION as the first uint32_t field. We read the header's current value for a clear
# message and extract the version each binary was built with from its own bytes.
HEADER_RE = re.compile(r"#\s*define\s+MKWVK_API_VERSION\s+(\d+)u?\b")


def header_api_version(root=ROOT):
    text = (Path(root) / "gpu" / "vk" / "vk_api.h").read_text(encoding="utf-8")
    m = HEADER_RE.search(text)
    return int(m.group(1)) if m else None


def _pe_sections(data):
    if len(data) < 0x40 or data[:2] != b"MZ":
        return None
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if pe + 24 > len(data) or data[pe:pe + 4] != b"PE\x00\x00":
        return None
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    optsz = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    if opt + optsz > len(data):
        return None
    magic = struct.unpack_from("<H", data, opt)[0]
    image_base = struct.unpack_from("<Q" if magic == 0x20B else "<I", data, opt + (24 if magic == 0x20B else 28))[0]
    sec0 = opt + optsz
    secs = []
    for i in range(nsec):
        off = sec0 + i * 40
        if off + 40 > len(data):
            break
        name = data[off:off + 8].rstrip(b"\x00").decode("ascii", "replace")
        vsize, rva, raw_sz, raw_off = struct.unpack_from("<IIII", data, off + 8)
        secs.append((name, image_base + rva, max(vsize, raw_sz), raw_off, raw_sz))
    return secs


def _elf_sections(data):
    if len(data) < 64 or data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
        return None
    shoff = struct.unpack_from("<Q", data, 40)[0]
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 58)
    if not shoff or shoff + shentsize * shnum > len(data) or shstrndx >= shnum:
        return None
    str_hdr = shoff + shstrndx * shentsize
    str_off, str_sz = struct.unpack_from("<QQ", data, str_hdr + 24)
    shstr = data[str_off:str_off + str_sz]
    secs = []
    for i in range(shnum):
        h = shoff + i * shentsize
        nm_off = struct.unpack_from("<I", data, h)[0]
        end = shstr.find(b"\x00", nm_off)
        name = shstr[nm_off:end if end != -1 else len(shstr)].decode("ascii", "replace")
        addr, offset, size = struct.unpack_from("<QQQ", data, h + 16)
        secs.append((name, addr, size, offset, size))
    return secs


def _va_In(secs, va):
    for _, base, span, raw_off, raw_sz in secs:
        if base <= va < base + span and va - base < raw_sz:
            return raw_off + (va - base)
    return None


def binary_api_version(path):
    """Return the MKWVK_API_VERSION baked into a Hookshot exe or renderer (.dll/.so), or None if unknown.

    Both MkwVkHost (in the exe) and MkwVkRenderer (in the renderer) begin with uint32_t version = MKWVK_API_VERSION
    followed by 64-bit function pointers into the binary's own code section. Scanning data sections for a small integer
    followed by eight pointers into .text finds the table uniquely without needing symbols or debug info.
    """
    data = Path(path).read_bytes()
    secs = _pe_sections(data) or _elf_sections(data)
    if not secs:
        return None
    code = [(b, b + s) for n, b, s, _, _ in secs if n in (".text",)]
    if not code:
        return None

    def in_code(p):
        return any(lo <= p < hi for lo, hi in code)

    found = set()
    for name, _, _, raw_off, raw_sz in secs:
        if name not in (".rdata", ".data", ".data.rel.ro", ".rodata"):
            continue
        blob = memoryview(data)[raw_off:raw_off + raw_sz]
        limit = len(blob) - 72
        for off in range(0, max(0, limit), 8):
            ver, pad = struct.unpack_from("<II", blob, off)
            if pad != 0 or not (1 <= ver <= 10000):
                continue
            ptrs = struct.unpack_from("<8Q", blob, off + 8)
            if all(in_code(p) for p in ptrs):
                found.add(ver)
    return found.pop() if len(found) == 1 else None


def _nm_symbols(path, flag):
    try:
        r = subprocess.run(["nm", "-D", flag, str(path)], capture_output=True, text=True, timeout=30)
    except FileNotFoundError:
        return None
    if r.returncode != 0:
        return None
    out = set()
    for line in r.stdout.splitlines():
        parts = line.split()
        if parts:
            sym = parts[-1].split("@")[0]
            out.add(sym)
    return out


# Standard C/C++/POSIX/libgcc/Vulkan/pthread runtime symbols a renderer .so gets from system libraries, not the game exe.
_SYSTEM_PREFIXES = (
    "__cxa_", "__gxx_", "__stack_chk", "__libc_", "__errno", "__assert", "__ctype_", "__isoc", "__snprintf",
    "__vfprintf", "__fprintf", "__printf", "__sprintf", "__memcpy", "__memmove", "__memset", "__strcpy", "__strncpy",
    "__strcat", "__stpcpy", "__realpath", "__stat", "__fstat", "__lxstat", "__xstat", "__fxstat", "__open", "__close",
    "__read", "__write", "__New", "_Unwind_", "_ZSt", "_ZTI", "_ZTS", "_ZTV", "_Zda", "_Zdl", "_Znaj", "_Znam",
    "_Znwj", "_Znwm", "_ITM_", "_Jv_", "pthread_", "sem_", "clock_", "dlopen", "dlclose", "dlsym", "dlerror", "dladdr",
    "vk", "xcb_", "X", "wl_", "SDL_", "zstd_", "ZSTD_", "m",
)


def check_linux_symbols(renderer, game_dir, exe):
    """On Linux, hookshot_vk.so resolves host symbols against the executable at dlopen(RTLD_NOW). Check with nm -D."""
    undef = _nm_symbols(renderer, "--undefined-only")
    if undef is None:
        return
    defined = _nm_symbols(exe, "--defined-only") or set()
    for so in Path(game_dir).glob("*.so*"):
        if so.name.startswith("hookshot_vk.so"):
            continue
        defined |= (_nm_symbols(so, "--defined-only") or set())
    # Only check symbols in the project's own namespaces (hos_*, nvn_*, rx_*, wgr_*, a64_*, mkwvk_*): glibc/libstdc++
    # symbols come from the system loader.
    own = ("hos_", "nvn_", "rx_", "wgr_", "a64_", "mkwvk_")
    missing = sorted(s for s in undef if s.startswith(own) and not s.startswith(_SYSTEM_PREFIXES) and s not in defined)
    if missing:
        raise SystemExit(
            f"error: {renderer} needs symbols that {exe} does not export: {', '.join(missing[:8])}"
            + (f" (+{len(missing) - 8} more)" if len(missing) > 8 else "")
        )


def find_game_exe(game_dir, is_so):
    names = ("hookshot", "hookshot.exe") if is_so else ("hookshot.exe", "hookshot")
    for n in names:
        p = Path(game_dir) / n
        if p.is_file():
            return p
    return None


def stage_renderer(built_path, game_dir, force=False):
    built = Path(built_path)
    gdir = Path(game_dir)
    if not built.is_file() or built.stat().st_size == 0:
        raise SystemExit(f"error: built renderer is missing or empty: {built}")
    if not gdir.is_dir():
        raise SystemExit(f"error: game folder does not exist: {gdir}")
    is_so = built.name.endswith(".so") or ".so." in built.name or built.read_bytes()[:4] == b"\x7fELF"
    target_name = "hookshot_vk.so" if is_so else "hookshot_vk.dll"
    exe = find_game_exe(gdir, is_so)
    if exe is None and not force:
        raise SystemExit(f"error: no hookshot executable in {gdir} (pass --force to stage anyway)")

    r_ver = binary_api_version(built)
    e_ver = binary_api_version(exe) if exe else None
    if r_ver is not None and e_ver is not None and r_ver != e_ver and not force:
        raise SystemExit(
            f"error: MKWVK_API_VERSION mismatch: {built.name} has {r_ver}, {exe.name} has {e_ver}; "
            "rebuild the game executable or base before staging this renderer"
        )
    if is_so and exe is not None and not force:
        check_linux_symbols(built, gdir, exe)

    staging = gdir / f"{target_name}.staging.{os.getpid()}"
    next_path = gdir / f"{target_name}.next"
    try:
        shutil.copy2(built, staging)
        os.replace(staging, next_path)
    finally:
        if staging.exists():
            try:
                staging.unlink()
            except OSError:
                pass
    return next_path, r_ver, e_ver


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("renderer", help="Path to the newly built hookshot_vk.dll or hookshot_vk.so")
    ap.add_argument("game_dir", help="Game folder containing hookshot.exe / hookshot")
    ap.add_argument("--force", action="store_true", help="Stage even if the executable is missing or versions differ")
    args = ap.parse_args(argv)
    next_path, r_ver, e_ver = stage_renderer(args.renderer, args.game_dir, force=args.force)
    ver_note = f" (MKWVK_API_VERSION {r_ver})" if r_ver is not None else ""
    print(f"staged {next_path}{ver_note}; next start with HOS_DEV_DLL_SWAP=1 will move it into place")
    return 0


if __name__ == "__main__":
    sys.exit(main())
