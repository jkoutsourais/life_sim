#!/usr/bin/env python3
"""Rewrite life_sim compile_commands entries for clangd (clang-cl + /imsvc)."""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

CLANG_CL = Path(r"C:/Program Files/LLVM/bin/clang-cl.exe")
CL_PATTERN = re.compile(
    r"C:\\PROGRA~2\\MICROS~2\\18\\BUILDT~1\\VC\\Tools\\MSVC\\1450~1\.357\\bin\\Hostx64\\x64\\cl\.exe"
)


def msvc_include_paths() -> list[str]:
    vcvars = Path(
        r"C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Auxiliary/Build/vcvars64.bat"
    )
    if vcvars.exists():
        cmd = f'call "{vcvars}" >nul && set INCLUDE'
        proc = subprocess.run(cmd, shell=True, capture_output=True, text=True)
        for line in proc.stdout.splitlines():
            if line.upper().startswith("INCLUDE="):
                return [p for p in line.split("=", 1)[1].split(";") if p]
    return [
        r"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.50.35717\include",
        r"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\VS\include",
        r"C:\Program Files (x86)\Windows Kits\10\include\10.0.26100.0\ucrt",
        r"C:\Program Files (x86)\Windows Kits\10\include\10.0.26100.0\um",
        r"C:\Program Files (x86)\Windows Kits\10\include\10.0.26100.0\shared",
    ]


def patch_entry(command: str, imsvc_flags: str) -> str:
    if not CL_PATTERN.search(command):
        return command
    clang_cl = f'"{CLANG_CL.as_posix()}"'
    replacement = f"{clang_cl} {imsvc_flags}"
    return CL_PATTERN.sub(lambda _m: replacement, command, count=1)


def write_clangd_config(include_paths: list[str], compile_commands: Path) -> None:
    """Fallback flags for headers (not listed in compile_commands.json)."""
    clangd_path = compile_commands.parent.parent.parent / ".clangd"
    lines = [
        "CompileFlags:",
        "  CompilationDatabase: backend/build",
        "  Add:",
    ]
    for path in include_paths:
        posix = Path(path).as_posix()
        lines.extend(["    - -isystem", f"    - {posix}"])
    lines.append("")
    clangd_path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <compile_commands.json>", file=sys.stderr)
        return 1

    path = Path(sys.argv[1])
    data = json.loads(path.read_text(encoding="utf-8"))
    include_paths = msvc_include_paths()
    imsvc_flags = " ".join(f'/imsvc "{p}"' for p in include_paths)
    write_clangd_config(include_paths, path)

    patched = 0
    for entry in data:
        file_path = entry.get("file", "").replace("\\", "/")
        if "/life_sim/backend/" not in file_path or "/_deps/" in file_path:
            continue
        new_cmd = patch_entry(entry["command"], imsvc_flags)
        if new_cmd != entry["command"]:
            entry["command"] = new_cmd
            patched += 1

    path.write_text(json.dumps(data, indent=2), encoding="utf-8")
    print(f"patched {patched} life_sim entries for clangd")
    print(f"wrote {path.parent.parent.parent / '.clangd'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
