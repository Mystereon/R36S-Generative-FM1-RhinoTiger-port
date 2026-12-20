#!/usr/bin/env python3
"""v32 theming guard: gfx.c's PALETTES must hold ten rows, one per
theme, and no two rows may agree — neither as a whole nor in the
hue-carrying steps 4-5 (before v32, four theme pairs shared their
screen steps exactly; this is the check that keeps that from
coming back). Usage: check_palettes.py <path to gfx.c>"""
import re
import sys

src = open(sys.argv[1]).read()
m = re.search(r"static const palette_t PALETTES\[\] = \{(.*?)\n\};", src, re.S)
assert m, "PALETTES table not found"
NEUTRALS = [(34, 34, 40), (74, 74, 82), (150, 150, 158)]
pals = []
for name, body in re.findall(r'\{"([A-Z]+)", \{([^}]*)\}\}', m.group(1)):
    steps = [tuple(map(int, s)) for s in re.findall(r"RGB\((\d+), (\d+), (\d+)\)", body)]
    if body.strip().startswith("NEUTRALS"):
        steps = NEUTRALS + steps
    pals.append((name, steps))
assert len(pals) == 10, f"want 10 palettes, got {len(pals)}"
for name, steps in pals:
    assert len(steps) == 5, f"{name}: want 5 steps, got {len(steps)}"
for i in range(10):
    for j in range(i + 1, 10):
        assert pals[i][1] != pals[j][1], f"palettes {pals[i][0]} and {pals[j][0]} are identical"
        assert pals[i][1][3:] != pals[j][1][3:], \
            f"palettes {pals[i][0]} and {pals[j][0]} share their hue steps"
print("theming: 10 palettes — every row distinct, every hue-step pair distinct")
