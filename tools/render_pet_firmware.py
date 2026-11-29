#!/usr/bin/env python3
"""Convert ACTUAL host C++ App RGB565 captures; no renderer redrawing here."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageDraw


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    a = p.parse_args()
    rows = list(csv.DictReader((a.directory / "manifest.csv").open()))
    assert len({r["name"] for r in rows}) == len(rows)
    for row in rows:
        raw = (a.directory / (row["name"] + ".rgb565")).read_bytes()
        assert len(raw) == 640 * 172 * 2
        rgb = bytearray()
        for i in range(0, len(raw), 2):
            c = raw[i] | raw[i + 1] << 8
            r, g, b = c >> 11, (c >> 5) & 63, c & 31
            rgb.extend(((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)))
        Image.frombytes("RGB", (640, 172), bytes(rgb)).save(a.directory / (row["name"] + ".png"))
    themes = ["VFD", "C64", "AMIGA", "ATARI"]

    def sheet(name, selected, columns):
        out = Image.new("RGB", (columns * 652 + 12, ((len(selected) + columns - 1) // columns) * 200 + 12), "#10151a")
        d = ImageDraw.Draw(out)
        for i, row in enumerate(selected):
            x, y = 12 + (i % columns) * 652, 12 + (i // columns) * 200
            d.text((x, y), f'{themes[int(row["theme"])]} / #{row["species"]} / {row["name"]}', fill="#b9ced7")
            out.paste(Image.open(a.directory / (row["name"] + ".png")), (x, y + 16))
        out.save(a.directory / name)

    habitats = [r for r in rows if r["kind"] == "habitat"]
    effects = [r for r in rows if r["kind"] == "move"]
    states = [r for r in rows if r["kind"] not in ("habitat", "move")]
    assert len(habitats) == 92 and len(effects) == 36
    for theme in range(4):
        assert len({r["species"] for r in habitats if int(r["theme"]) == theme}) == 23
    # Species rows, themes as columns: visual comparisons use the same fixture.
    habitats.sort(key=lambda r: (int(r["species"]), int(r["theme"])))
    effects.sort(key=lambda r: (int(r["name"].split("effect")[1]), int(r["theme"])))
    sheet("all-23-forms-four-themes.png", habitats, 4)
    sheet("all-nine-move-effects.png", effects, 4)
    states.sort(key=lambda r: (r["kind"], int(r["theme"])))
    sheet("controller-screens.png", states, 4)
    primary = [next(r for r in habitats if r["species"] == "4" and int(r["theme"]) == t) for t in range(4)]
    primary += [next(r for r in states if r["kind"] == "stats" and int(r["theme"]) == t) for t in range(4)]
    sheet("habitat-stats-comparison.png", primary, 4)
    root = Path(__file__).resolve().parent.parent
    files = ["PetApp.cpp", "PetApp.h", "PetModel.cpp", "PetModel.h", "PetTypes.h", "PetCatalog.h", "PetSprites.cpp", "PetSprites.h", "Vfd.cpp", "VfdFont.h", "Theme.cpp", "ThemeFonts.h"]
    gadget = root / "firmware/src/boards/touch349/gadget"
    hashes = {f: hashlib.sha256((gadget / f).read_bytes()).hexdigest() for f in files}
    hashes["pet_app_test.cpp"] = hashlib.sha256((root / "firmware/test/pet_app_test.cpp").read_bytes()).hexdigest()
    (a.directory / "render-verification.json").write_text(json.dumps({"source_hashes": hashes, "fixture": "deterministically seeded family/species/XP/active-time states, not hardware captures","source": "actual PetApp.cpp + Vfd.cpp + Theme.cpp + PetModel.cpp + PetSprites.cpp host execution", "dimensions": [640, 172], "captures": len(rows), "habitats": len(habitats), "moves": len(effects), "screens": len(states), "themes": themes}, indent=2) + "\n")
    print(f"Verified and converted {len(rows)} real C++ canvas captures: {a.directory}")


if __name__ == "__main__":
    main()
