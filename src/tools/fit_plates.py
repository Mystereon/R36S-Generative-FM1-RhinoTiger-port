#!/usr/bin/env python3
"""v32 theming: fit the ten theme master artworks onto the four
geometry-family templates, producing the 40 shipped plates.

The generator does not respect zones natively (the themeplate
prototype's finding), so fitting is a real step, not a resize:
each family darkens the regions the live UI owns — the header band
(firmware 48 px, host 28-36 px), the content field, and the knob
strip's shelf (divider at y384) — with feathered multiply masks,
so text stays legible over art in every theme while the framing
art at the edges survives at full strength.

Masters: plates/masters/media-generation-plate-master-<theme>-*.webp
Output:  plates/plate_<theme>_<family>.png (640x480), families
fw / vis / list / stage. Contact sheets land in plates/sheets/.

Usage: python3 src/tools/fit_plates.py
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

SRC = Path(__file__).resolve().parent.parent
MASTERS = SRC.parent / "plates" / "masters"
OUT = SRC.parent / "plates"
SHEETS = OUT / "sheets"
THEMES = ["neon", "acid", "infra", "ice", "mono", "ember", "violet", "forest", "blood", "solar"]

# family -> list of (rect, multiply factor): the live UI's zones
FAMILIES = {
    "fw":    [((0, 0, 640, 48), 0.55), ((4, 50, 476, 378), 0.30), ((484, 4, 636, 378), 0.45), ((0, 382, 640, 480), 0.50)],
    "vis":   [((0, 0, 640, 28), 0.55), ((0, 30, 640, 378), 0.50), ((0, 382, 640, 480), 0.50)],
    "list":  [((0, 0, 640, 36), 0.55), ((4, 38, 636, 378), 0.28), ((0, 382, 640, 480), 0.50)],
    "stage": [((0, 0, 640, 36), 0.55), ((4, 38, 636, 378), 0.40), ((0, 382, 640, 480), 0.50)],
}


def darken(im, rect, factor, feather=12):
    mask = Image.new("L", im.size, 0)
    d = ImageDraw.Draw(mask)
    d.rectangle(rect, fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(feather))
    dark = im.point(lambda v: int(v * factor))
    return Image.composite(dark, im, mask)


# per-theme global multiply applied before the family zones: MONO's
# master has a bright photocopier-grey surround that would leave
# the header and shelf too light for white ink even after zoning.
GLOBAL = {"mono": 0.45}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    SHEETS.mkdir(parents=True, exist_ok=True)
    for theme in THEMES:
        hits = sorted(MASTERS.glob(f"media-generation-plate-master-{theme}-*.webp"))
        assert hits, f"no master for {theme}"
        master = Image.open(hits[0]).convert("RGB").resize((640, 480), Image.LANCZOS)
        if theme in GLOBAL:
            g = GLOBAL[theme]
            master = master.point(lambda v: int(v * g))
        fitted = {}
        for fam, zones in FAMILIES.items():
            im = master
            for rect, f in zones:
                im = darken(im, rect, f)
            out = OUT / f"plate_{theme}_{fam}.png"
            im.save(out, optimize=True)
            fitted[fam] = im
            print(f"{out.name}: {out.stat().st_size} B")
        sheet = Image.new("RGB", (640, 480))
        for i, fam in enumerate(["fw", "vis", "list", "stage"]):
            sheet.paste(fitted[fam].resize((320, 240), Image.LANCZOS),
                        ((i % 2) * 320, (i // 2) * 240))
        sheet.save(SHEETS / f"sheet-{theme}.png", optimize=True)
    print("done: 40 plates + 10 contact sheets")


if __name__ == "__main__":
    main()
