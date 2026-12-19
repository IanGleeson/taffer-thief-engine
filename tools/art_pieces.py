"""The game's art by name: pieces of the menus' frame art for mods' pages (Taffer's Engine 1.9.0, docs/ui.md).

    python tools/art_pieces.py [--game <game folder>] [--measure] [--pictures <folder>]

Each piece is a rectangle of one of the game's own textures in base.kpf, at 1x and 2x (the 2x art isn't always exactly
twice the 1x: its rectangles are measured on the art, not scaled). Nothing of the art is stored here or shipped: the
menus cut the pieces out of the player's own files at run time, through the stylesheet's sprites.

  - writes tfengine/menu/rcss/tfe_art.rcss (the sprites) and docs/art-names.md (the list for modders);
  - checks every piece against the art by its fingerprint in tools/art_pieces.json (a few average colours, no pixels):
    after a game update it names the pieces whose art moved or changed;
  - --measure: takes the fingerprints again from the current art (after checking a changed piece by eye);
  - --pictures <folder>: writes a picture of each piece there, for looking at (local only: never commit them).
"""
import argparse, io, json, os, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
FP_FILE = os.path.join(HERE, 'art_pieces.json')

PAUSE = 'menu_fg_pause_objectives_16-10'
SHOP = 'menu_fg_shop_16-10'
POPUP = 'menu_fg_tech_popup1_nobutton'
OPTIONS = 'menu_fg_options'
# The menus draw a frame picture centred in its element (image(... scale-none)): menu_fg_options (1384 x 1016, 2x 2776 x
# 2032) sits 4dp in and 2dp down in its 1392 x 1020dp window at 1x, 2dp in and 2dp down at 2x, so its 2x rects are
# 4px right of twice the 1x ones and the tab bar goes at 202, 38dp (ext/tpl_options.rcss).
# name: (texture, 1x rect, 2x rect, what it is). Rects: x, y, w, h in pixels. Measured 19 December 2026 (build 6B1C7F6F).
PIECES = {
    'tfe_pause_plate_l':   (PAUSE, (1048, 0, 47, 118), (2082, 0, 94, 238),
                            "pause menu tab plate: its left pillar and border (tab bar, left piece)"),
    'tfe_pause_plate_m':   (PAUSE, (1120, 0, 80, 118), (2226, 0, 160, 238),
                            "pause menu tab plate: top and bottom border round the window (tab bar, middle piece, repeats)"),
    'tfe_pause_plate_r':   (PAUSE, (1285, 0, 21, 118), (2561, 0, 42, 238),
                            "pause menu tab plate: its right border (tab bar, right piece)"),
    'tfe_pause_plate_end': (PAUSE, (1306, 0, 19, 118), (2603, 0, 38, 238),
                            "pause menu tab plate: the pillar after the last plate"),
    'tfe_options_plate_l':   (OPTIONS, (198, 36, 18, 84), (400, 72, 36, 168),
                              "Options tab strip: its left edge (tab bar, the first plate's left piece)"),
    'tfe_options_plate_post': (OPTIONS, (442, 36, 18, 84), (888, 72, 36, 168),
                              "Options tab strip: a post between two plates (tab bar, left piece)"),
    'tfe_options_plate_m':   (OPTIONS, (240, 36, 160, 84), (484, 72, 320, 168),
                              "Options tab strip: top and bottom border round the window (tab bar, middle piece, repeats)"),
    'tfe_options_plate_r':   (OPTIONS, (404, 36, 4, 84), (812, 72, 8, 168),
                              "Options tab strip: a plate's right end (tab bar, right piece)"),
    'tfe_options_plate_end': (OPTIONS, (1172, 36, 16, 84), (2348, 72, 32, 168),
                              "Options tab strip: its right edge, after the last plate"),
    'tfe_shop_box':        (SHOP, (1400, 0, 336, 90), (2789, 0, 669, 180),
                            "the shop's Cash frame (framed box; stretches)"),
    'tfe_popup':           (POPUP, (0, 0, 1056, 440), (0, 0, 2112, 880),
                            "a dialog's frame, title band and panel (popup frame, outer)"),
    'tfe_popup_inner':     (POPUP, (90, 150, 876, 240), (180, 300, 1752, 480),
                            "a dialog's frame: the part that stretches (popup frame, inner)"),
}
TOLERANCE = 6.0   # average difference (0-255) of the fingerprint's colours before a piece counts as changed


def load(z, name):
    from PIL import Image
    return Image.open(io.BytesIO(z.read('menu/assets/' + name + '.dds'))).convert('RGBA')


def fingerprint(img, rect):
    """4 x 4 average colours of the rectangle (48 numbers): enough to see art move or change, nothing to rebuild it from."""
    x, y, w, h = rect
    if x + w > img.size[0] or y + h > img.size[1]:
        return None
    c = img.crop((x, y, x + w, y + h)).convert('RGB').resize((4, 4))
    return [round(float(v), 1) for v in c.tobytes()]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', default=os.path.dirname(REPO), help='the game folder (holds base.kpf)')
    ap.add_argument('--measure', action='store_true')
    ap.add_argument('--pictures')
    a = ap.parse_args()
    z = zipfile.ZipFile(os.path.join(a.game, 'base.kpf'))
    cache = {}
    def tex(name):
        if name not in cache:
            cache[name] = load(z, name)
        return cache[name]

    saved = json.load(open(FP_FILE)) if os.path.exists(FP_FILE) else {}
    now, bad = {}, []
    for nm, (t, r1, r2, _) in PIECES.items():
        f1, f2 = fingerprint(tex(t), r1), fingerprint(tex(t + '@2x'), r2)
        if f1 is None or f2 is None:
            bad.append(f'{nm}: its rectangle is outside {t} (the texture changed size)')
            continue
        now[nm] = [f1, f2]
        if nm in saved and not a.measure:
            for res, (old, new) in zip(('1x', '2x'), zip(saved[nm], now[nm])):
                d = sum(abs(p - q) for p, q in zip(old, new)) / len(old)
                if d > TOLERANCE:
                    bad.append(f'{nm} ({res}): the art differs from when it was measured (average {d:.1f})')
        elif nm not in saved and not a.measure:
            bad.append(f'{nm}: no fingerprint yet (run with --measure once it looks right)')
    if a.measure:
        json.dump(now, open(FP_FILE, 'w', newline='\n'), indent=1)
        print(f'fingerprints of {len(now)} pieces written to {FP_FILE}')
    for b in bad:
        print('CHECK', b)

    # the stylesheet: one @spritesheet per texture and resolution
    by_tex = {}
    for nm, (t, r1, r2, _) in PIECES.items():
        by_tex.setdefault(t, []).append((nm, r1, r2))
    out = ['/* Taffer\'s Engine: the game\'s art by name (docs/ui.md). Written by tools/art_pieces.py: do not edit.',
           '   Each sprite is a piece of the game\'s own texture, cut by the menus at run time; nothing of the art is shipped. */', '']
    for t, rows in by_tex.items():
        out += ['@spritesheet {', f'    src: "/menu/assets/{t}.dds";']
        out += [f'    {nm}: {r[0]}px {r[1]}px {r[2]}px {r[3]}px;' for nm, r, _ in rows]
        out += ['}', '', '@media (min-resolution: 1.2x) {', '    @spritesheet {', f'        src: "/menu/assets/{t}@2x.dds";', '        resolution: 2x;']
        out += [f'        {nm}: {r[0]}px {r[1]}px {r[2]}px {r[3]}px;' for nm, _, r in rows]
        out += ['    }', '}', '']
    css = os.path.join(REPO, 'tfengine', 'menu', 'rcss', 'tfe_art.rcss')
    open(css, 'w', newline='\r\n').write('\n'.join(out))

    doc = ['# The game\'s art by name', '',
           'Pieces of the menus\' frame art that a mod\'s page can use by name, as `decorator: image(<name>)` and in the',
           'widgets ([ui.md](ui.md)). They are cut from the player\'s own game files when the menus load: nothing of the',
           'art is in Taffer\'s Engine. Written by `tools/art_pieces.py` (run it with `--pictures <folder>` to see them).', '',
           '| Name | Size (dp) | From | What it is |', '| --- | --- | --- | --- |']
    for nm, (t, r1, _, what) in PIECES.items():
        doc.append(f'| `{nm}` | {r1[2]} x {r1[3]} | {t} | {what} |')
    doc += ['', 'The game\'s own named sprites (`menu/rcss/sprites.rcss` in base.kpf: arrows, check boxes, sliders, the main',
            'menu\'s button tiles, backgrounds and frames) work the same way, by their names.', '']
    open(os.path.join(REPO, 'docs', 'art-names.md'), 'w', newline='\r\n').write('\n'.join(doc))
    print(f'wrote {css} and docs/art-names.md ({len(PIECES)} pieces)')

    if a.pictures:
        os.makedirs(a.pictures, exist_ok=True)
        for nm, (t, r1, r2, _) in PIECES.items():
            for res, r, src in (('1x', r1, t), ('2x', r2, t + '@2x')):
                x, y, w, h = r
                tex(src).crop((x, y, x + w, y + h)).save(os.path.join(a.pictures, f'{nm}_{res}.png'))
        print(f'pictures in {a.pictures} (local only: never commit them)')
    return 1 if bad and not a.measure else 0


if __name__ == '__main__':
    sys.exit(main())
