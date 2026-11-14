"""Checks for scripts/stage_renderer.py and host/rx_backend.c's HOS_DEV_DLL_SWAP."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import stage_renderer as sr  # noqa: E402


def _fake_pe_with_version(version):
    """Build a minimal 64-bit PE image with .text and .rdata containing a table starting with `version` and 8 pointers."""
    dos = bytearray(0x40)
    dos[:2] = b"MZ"
    struct.pack_into("<I", dos, 0x3C, 0x40)
    pe = bytearray(4 + 20)
    pe[:4] = b"PE\x00\x00"
    struct.pack_into("<HHIIIHH", pe, 4, 0x8664, 2, 0, 0, 0, 240, 0x22)
    opt = bytearray(240)
    struct.pack_into("<H", opt, 0, 0x20B)
    image_base = 0x180000000
    struct.pack_into("<Q", opt, 24, image_base)
    secs = bytearray(80)
    # .text at RVA 0x1000, raw 0x200, size 0x200
    secs[0:6] = b".text\x00"
    struct.pack_into("<IIII", secs, 8, 0x200, 0x1000, 0x200, 0x200)
    # .rdata at RVA 0x2000, raw 0x400, size 0x200
    secs[40:47] = b".rdata\x00"
    struct.pack_into("<IIII", secs, 48, 0x200, 0x2000, 0x200, 0x400)
    hdr = dos + pe + opt + secs
    hdr += b"\x00" * (0x200 - len(hdr))
    text = b"\xC3" * 0x200
    rdata = bytearray(0x200)
    code_va = image_base + 0x1000
    struct.pack_into("<II8Q", rdata, 16, version, 0, *(code_va + i * 16 for i in range(8)))
    return bytes(hdr + text + rdata)


class StageRendererTests(unittest.TestCase):
    def test_header_and_pe_api_version_extraction(self):
        hdr_ver = sr.header_api_version(ROOT)
        self.assertIsNotNone(hdr_ver)
        self.assertGreaterEqual(hdr_ver, 22)
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "hookshot_vk.dll"
            p.write_bytes(_fake_pe_with_version(hdr_ver))
            self.assertEqual(sr.binary_api_version(p), hdr_ver)

    def test_stage_happy_path_and_atomic_next(self):
        ver = sr.header_api_version(ROOT)
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            built = td / "build" / "hookshot_vk.dll"
            built.parent.mkdir()
            payload = _fake_pe_with_version(ver)
            built.write_bytes(payload)
            gdir = td / "game"
            gdir.mkdir()
            (gdir / "hookshot.exe").write_bytes(_fake_pe_with_version(ver))
            (gdir / "hookshot_vk.dll").write_bytes(b"old-locked-bytes")

            next_path, r_ver, e_ver = sr.stage_renderer(built, gdir)
            self.assertEqual(next_path, gdir / "hookshot_vk.dll.next")
            self.assertEqual(r_ver, ver)
            self.assertEqual(e_ver, ver)
            self.assertEqual(next_path.read_bytes(), payload)
            # Active DLL untouched while "running", and no .staging leftover.
            self.assertEqual((gdir / "hookshot_vk.dll").read_bytes(), b"old-locked-bytes")
            self.assertEqual(list(gdir.glob("*.staging.*")), [])

    def test_stage_rejects_version_mismatch(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            built = td / "hookshot_vk.dll"
            built.write_bytes(_fake_pe_with_version(99))
            gdir = td / "game"
            gdir.mkdir()
            (gdir / "hookshot.exe").write_bytes(_fake_pe_with_version(98))
            with self.assertRaises(SystemExit) as cm:
                sr.stage_renderer(built, gdir)
            self.assertIn("MKWVK_API_VERSION mismatch", str(cm.exception))
            self.assertFalse((gdir / "hookshot_vk.dll.next").exists())


class DevDllSwapHostTests(unittest.TestCase):
    """Build dev_dll_swap from host/rx_backend.c with a small harness and run it on a temp directory."""

    def test_host_swap_outcomes(self):
        src = (ROOT / "host" / "rx_backend.c").read_text(encoding="utf-8")
        a = src.index("static void dev_dll_swap(const char *path) {")
        b = src.index("\n}\n", a) + 3
        fn = src[a:b]
        harness = (
            "#define WIN32_LEAN_AND_MEAN\n#include <windows.h>\n#include <stdio.h>\n#include <string.h>\n"
            '#include "hookshot_env.h"\n'
            "static void hos_log(const char *fmt, ...) { (void)fmt; }\n" + fn +
            "int main(int argc, char **argv) { if (argc > 1) dev_dll_swap(argv[1]); return 0; }\n"
        )
        cc = shutil.which("clang") or shutil.which("gcc") or shutil.which("cc")
        if not cc:
            self.skipTest("no C compiler on PATH")
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            c_path = td / "swap_test.c"
            exe = td / ("swap_test.exe" if os.name == "nt" else "swap_test")
            c_path.write_text(harness, encoding="utf-8")
            cmd = [cc, "-std=gnu11", "-O1", "-D_GNU_SOURCE", "-I", str(ROOT / "gpu" / "vk" / "compat"),
                   str(c_path), "-o", str(exe)]
            if os.name != "nt":
                cmd[4:4] = ["-I", str(ROOT / "host" / "posix"), str(ROOT / "host" / "posix" / "win32_posix.c"),
                            "-lpthread", "-ldl"]
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode != 0:
                self.fail(f"compiler failed: {r.stderr}")

            # 1. With HOS_DEV_DLL_SWAP unset / 0: .next stays untouched.
            g1 = td / "g1"
            g1.mkdir()
            dll = g1 / "hookshot_vk.dll"
            nxt = g1 / "hookshot_vk.dll.next"
            prv = g1 / "hookshot_vk.dll.prev"
            dll.write_bytes(b"v1")
            nxt.write_bytes(b"v2")
            env = {k: v for k, v in os.environ.items() if k != "HOS_DEV_DLL_SWAP"}
            subprocess.run([str(exe), str(dll)], env=env, check=True)
            self.assertEqual(dll.read_bytes(), b"v1")
            self.assertTrue(nxt.exists())
            self.assertFalse(prv.exists())

            env["HOS_DEV_DLL_SWAP"] = "0"
            subprocess.run([str(exe), str(dll)], env=env, check=True)
            self.assertEqual(dll.read_bytes(), b"v1")
            self.assertTrue(nxt.exists())

            # 2. With HOS_DEV_DLL_SWAP=1 and .next present: current -> .prev, .next -> current.
            env["HOS_DEV_DLL_SWAP"] = "1"
            subprocess.run([str(exe), str(dll)], env=env, check=True)
            self.assertEqual(dll.read_bytes(), b"v2")
            self.assertEqual(prv.read_bytes(), b"v1")
            self.assertFalse(nxt.exists())

            # 3. Second launch with no .next: current and .prev stay as they are.
            subprocess.run([str(exe), str(dll)], env=env, check=True)
            self.assertEqual(dll.read_bytes(), b"v2")
            self.assertEqual(prv.read_bytes(), b"v1")

            # 4. On Linux, load_vulkan passes ".../hookshot_vk.dll" while the file on disk is hookshot_vk.so(.next).
            if os.name != "nt":
                g2 = td / "g2"
                g2.mkdir()
                so = g2 / "hookshot_vk.so"
                so_nxt = g2 / "hookshot_vk.so.next"
                so_prv = g2 / "hookshot_vk.so.prev"
                so.write_bytes(b"so-v1")
                so_nxt.write_bytes(b"so-v2")
                subprocess.run([str(exe), str(g2 / "hookshot_vk.dll")], env=env, check=True)
                self.assertEqual(so.read_bytes(), b"so-v2")
                self.assertEqual(so_prv.read_bytes(), b"so-v1")
                self.assertFalse(so_nxt.exists())


if __name__ == "__main__":
    unittest.main()
