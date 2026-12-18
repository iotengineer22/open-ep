#!/usr/bin/env python3
"""
Portable build helper for nRF Connect SDK (Zephyr RTOS) on nRF9151-DK.

If your repository path contains non-ASCII characters (common on Windows),
this script mirrors the source tree into an ASCII staging directory before
running `west build -b nrf9151dk/nrf9151/ns`.

Environment variables (optional):
  NCS_ROOT            Path to nRF Connect SDK installation (default: C:\\ncs\\v3.2.4 or $ZEPHYR_BASE/..)
  NCS_TOOLCHAIN_ROOT  Path to nRF Connect SDK toolchain directory (auto-detected if under C:\\ncs\\toolchains)
  BUILD_STAGING_DIR   Optional ASCII staging directory (default: <repo>/build if ASCII, else C:\\ncs\\nrf9151_pixpaper_213c)
"""

import glob
import os
import shutil
import subprocess
import sys


def is_ascii(s: str) -> bool:
    try:
        s.encode("ascii")
        return True
    except UnicodeEncodeError:
        return False


def find_toolchain_root() -> str | None:
    env_tc = os.environ.get("NCS_TOOLCHAIN_ROOT")
    if env_tc and os.path.isdir(env_tc):
        return env_tc
    candidates = sorted(glob.glob(r"C:\ncs\toolchains\*"))
    for c in candidates:
        if os.path.isdir(os.path.join(c, "opt", "zephyr-sdk")):
            return c
    return None


def main() -> None:
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ncs_root = os.environ.get("NCS_ROOT")
    if not ncs_root:
        if os.environ.get("ZEPHYR_BASE"):
            ncs_root = os.path.dirname(os.environ["ZEPHYR_BASE"])
        elif os.path.isdir(r"C:\ncs\v3.2.4"):
            ncs_root = r"C:\ncs\v3.2.4"
        else:
            ncs_root = repo_root

    env = os.environ.copy()
    tc_root = find_toolchain_root()
    if tc_root:
        path_entries = [
            os.path.join(tc_root, "bin"),
            os.path.join(tc_root, "mingw64", "bin"),
            os.path.join(tc_root, "opt", "bin"),
            os.path.join(tc_root, "opt", "bin", "Scripts"),
            os.path.join(tc_root, "opt", "zephyr-sdk", "arm-zephyr-eabi", "bin"),
            os.path.join(tc_root, "nrfutil", "bin"),
        ]
        env["PATH"] = os.pathsep.join(path_entries) + os.pathsep + env.get("PATH", "")
        env["ZEPHYR_TOOLCHAIN_VARIANT"] = "zephyr"
        env["ZEPHYR_SDK_INSTALL_DIR"] = os.path.join(tc_root, "opt", "zephyr-sdk")
        env["PYTHONPATH"] = os.pathsep.join([
            os.path.join(tc_root, "opt", "bin"),
            os.path.join(tc_root, "opt", "bin", "Lib"),
            os.path.join(tc_root, "opt", "bin", "Lib", "site-packages"),
        ])

    app_dir = repo_root
    if not is_ascii(repo_root) and os.name == "nt":
        app_dir = os.environ.get("BUILD_STAGING_DIR", r"C:\ncs\nrf9151_pixpaper_213c_rel")
        print(f"Mirroring non-ASCII workspace to ASCII staging dir: {app_dir}")
        os.makedirs(app_dir, exist_ok=True)
        for item in ["CMakeLists.txt", "Kconfig", "prj.conf", "boards", "cert", "src"]:
            src_p = os.path.join(repo_root, item)
            dst_p = os.path.join(app_dir, item)
            if os.path.isdir(src_p):
                if os.path.exists(dst_p):
                    shutil.rmtree(dst_p)
                shutil.copytree(src_p, dst_p)
            elif os.path.isfile(src_p):
                shutil.copy2(src_p, dst_p)

    build_dir = os.path.join(app_dir, "build")
    cmd = [
        "west", "build",
        "-p", "always",
        "-b", "nrf9151dk/nrf9151/ns",
        app_dir,
        "-d", build_dir,
    ]
    print("Running:", " ".join(cmd))
    res = subprocess.run(cmd, cwd=ncs_root, env=env, shell=(os.name == "nt"))
    if res.returncode != 0:
        sys.exit(res.returncode)

    hex_path = os.path.join(build_dir, "merged.hex")
    print(f"\n[SUCCESS] Firmware image ready: {hex_path}")
    print(f"Flash with: nrfjprog --program {hex_path} --sectorerase --reset --verify")


if __name__ == "__main__":
    main()
