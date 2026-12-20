#!/usr/bin/env python3
"""Finds `#include <regex>` outside tests. The core has one regex engine, dd::js::Regex
(src/base/include/diadraw/base/js_regex.hpp): std::regex differs between libstdc++, libc++ and
MSVC, works on bytes rather than code points, is several times slower on libc++ (macOS, WebAssembly)
and overflows the stack on long input with libstdc++. Exits 1 when it finds one.

Usage (from the repo root): python3 tools/check-no-std-regex.py
"""
from pathlib import Path
import re
import sys

ROOTS = ["src", "bindings"]
SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".hxx", ".inc", ".mm"}
INCLUDE = re.compile(r"^\s*#\s*include\s*<regex>", re.M)


def main() -> int:
    found = []
    for root in ROOTS:
        for path in sorted(Path(root).rglob("*")):
            if path.suffix not in SUFFIXES or "tests" in path.parts or not path.is_file():
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            for m in INCLUDE.finditer(text):
                found.append(f"{path}:{text.count(chr(10), 0, m.start()) + 1}")
    for where in found:
        print(f"{where}: #include <regex>; use dd::js::Regex (diadraw/base/js_regex.hpp)")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
