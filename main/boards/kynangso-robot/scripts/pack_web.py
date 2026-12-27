"""Compile the UI literals with the target compiler and gzip them for HTTP."""
import gzip
from pathlib import Path
import subprocess
import sys
import tempfile

from elftools.elf.elffile import ELFFile

BOARD = Path(__file__).resolve().parents[1]
UI = BOARD / "web/ui"
PAGES = ("kIndexHtml", "kStorageHtml", "kRobotTimePage", "kRobotTvPage", "kBluetoothHtml")


def pages(compiler):
    # Let C++ expand navigation and theme macros, including adjacent raw strings.
    headers = sorted(UI.glob("*web_ui.h"))
    source = "".join(f'#include "web/ui/{h.name}"\n' for h in headers)
    source += "using namespace kynangso::web_ui;\n"
    source += "const char* pages[] = {" + ",".join(PAGES) + "};\n"
    with tempfile.TemporaryDirectory() as tmp:
        obj = Path(tmp) / "pages.o"
        subprocess.run([compiler, "-std=gnu++23", "-I", str(BOARD), "-x", "c++",
                        "-c", "-", "-o", str(obj)], input=source.encode(), check=True)
        with obj.open("rb") as stream:
            elf = ELFFile(stream)
            symbols = list(elf.get_section_by_name(".symtab").iter_symbols())
            for name in PAGES:
                symbol, = (s for s in symbols if name in s.name and s["st_info"]["type"] == "STT_OBJECT")
                data = elf.get_section(symbol["st_shndx"]).data()
                start = symbol["st_value"]
                yield name, data[start:start + symbol["st_size"] - 1]
    scripts = ("vendor/omggif.js", "vendor/gifenc.js", "face_theme_gif_worker.js")
    yield "kGifWorker", b"var exports = {};\n" + b"\n".join((UI / f).read_bytes() for f in scripts)


def generate(compiler, output):
    lines = ["#pragma once", "namespace kynangso::web_ui {"]
    for name, data in pages(compiler):
        packed = gzip.compress(data, compresslevel=9, mtime=0)
        print(f"{name}: {len(data)} -> {len(packed)} bytes")
        lines.append(f"inline constexpr unsigned char {name}[] = {{")
        for i in range(0, len(packed), 32):
            lines.append(",".join(map(str, packed[i:i+32])) + ",")
        lines.append("};")
    lines.append("}")
    Path(output).write_text("\n".join(lines), encoding="ascii")


if __name__ == "__main__":
    generate(*sys.argv[1:])
