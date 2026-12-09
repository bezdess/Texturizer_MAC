"""Generate the private GATX key header for compatible builds."""
import os
import re
from pathlib import Path

key = os.environ.get("TEXTURIZER_GATX_KEY", "")
if not re.fullmatch(r"[0-9a-fA-F]{192}", key):
    raise SystemExit("Set TEXTURIZER_GATX_KEY to the 96-byte build key in hex.")

lines = ["#pragma once", "#ifdef __clang__", "#pragma clang system_header", "#endif"]
for index, name in enumerate(("kA", "kB", "kC")):
    part = bytes.fromhex(key[index * 64:(index + 1) * 64])
    literals = ", ".join(f"0x{value:02x}" for value in part)
    lines.append(f"static const uint8_t {name}[32] = {{ {literals} }};")

path = Path(__file__).resolve().parents[1] / "Source" / "GatxKey.generated.h"
path.write_text("\n".join(lines) + "\n", encoding="ascii")
