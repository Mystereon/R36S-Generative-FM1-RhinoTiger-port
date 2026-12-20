#!/usr/bin/env python3
"""v32 theming: generate generated/felucca_font.h with ALL ten theme
font sets. Runs rt/base/tools/gen_font.py once per theme with
X0X_FONTSET + X0X_PREFIX, concatenates the results (dropping the
repeated prologue of each subsequent set), and appends the FONT_SETS
table + font_cur + the FONT_T..FONT_L macros that app.c's existing
call sites resolve through.

Theme -> gen_font set (see THEMING-V2-DESIGN.md section 2):
  NEON barlow (the reference look, data identical to v31's bundled
  header), ACID rajdhani, INFRA sharetech (Share Tech Mono), ICE
  inter, MONO terminus (BDF), EMBER spacegrotesk, VIOLET violet
  (Orbitron M/L over Rajdhani), FOREST chakra (with the T role the
  upstream set lacked), BLOOD blood (Terminus BDF M/L over Share
  Tech Mono), SOLAR solar (Cinzel M/L over Inter).

Usage: python3 tools/gen_theme_fonts.py [out.h]
Needs python3 + Pillow and the vendored faces in
rt/base/assets/fonts/ (all SIL OFL 1.1; licence files beside them).
"""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE.parent
GEN_FONT = SRC / "rt" / "base" / "tools" / "gen_font.py"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else SRC / "generated" / "felucca_font.h"
WORK = SRC / "generated" / "fonts"
WORK.mkdir(parents=True, exist_ok=True)

THEMES = [  # (theme name, gen_font set) — index order is app.c's THEME order
    ("NEON", "barlow"),
    ("ACID", "rajdhani"),
    ("INFRA", "sharetech"),
    ("ICE", "inter"),
    ("MONO", "terminus"),
    ("EMBER", "spacegrotesk"),
    ("VIOLET", "violet"),
    ("FOREST", "chakra"),
    ("BLOOD", "blood"),
    ("SOLAR", "solar"),
]
ROLES = ["T", "XS", "S", "B", "M", "L"]

chunks = []
for i, (theme, fontset) in enumerate(THEMES):
    part = WORK / f"font_{theme.lower()}.h"
    env = dict(os.environ, X0X_FONTSET=fontset, X0X_PREFIX=f"{theme}_")
    subprocess.run([sys.executable, str(GEN_FONT), str(part)], env=env, check=True)
    lines = part.read_text().splitlines()
    if i > 0:
        # drop the repeated prologue (#pragma once / include / FONT_PAD)
        lines = [l for l in lines if not (
            l.startswith("#pragma once") or l.startswith("#include <stdint.h>")
            or l.startswith("#define FONT_PAD"))]
    chunks.append("\n".join(lines))

footer = ["", "/* ---- v32 theming: the per-theme font table (tools/gen_theme_fonts.py) ----",
          "/* font_cur holds the live theme's six roles; theme_apply() in",
          " * app.c repoints it on a theme switch. The FONT_T..FONT_L macros",
          " * keep every existing &FONT_X call site compiling unchanged. */",
          "enum { FONT_ROLE_T, FONT_ROLE_XS, FONT_ROLE_S, FONT_ROLE_B, FONT_ROLE_M, FONT_ROLE_L };",
          "static const felucca_font_t *const FONT_SETS[10][6] = {"]
for theme, _ in THEMES:
    footer.append("    { " + ", ".join(f"&FONT_{theme}_{r}" for r in ROLES) + " },")
footer.append("};")
footer.append("static const felucca_font_t *font_cur[6] = { "
              + ", ".join(f"&FONT_NEON_{r}" for r in ROLES) + " };")
for r in ROLES:
    footer.append(f"#define FONT_{r} (*font_cur[FONT_ROLE_{r}])")
footer.append("")

OUT.write_text("\n".join(chunks + footer))
print(f"wrote {OUT} ({OUT.stat().st_size} B)")
