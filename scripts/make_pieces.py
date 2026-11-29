"""The SVG piece sets (BL-43): each set's 6 shapes drawn in two palettes, white and black.

    python scripts/make_pieces.py          (no packages needed)

Writes ChessGui/ChessGui/pics/pieces/<set>/{w,b}{K,Q,R,B,N,P}.svg (named as in FEN: wN the white knight).
The default set, Classic, is the PNGs in pics/white/ and pics/black/, not made here.

  obsidian   hourglass bodies with crossing lines, gold diamonds, a stepped base
  solstice   the "Solstice Chess" drawings: bold outlines (light on the black pieces), gold gems and lines

A shape is a list of (role, element); the role gives its colours and stroke:
  body    filled with the side's body colour, outlined in its edge colour
  line    an inner line in the set's line colour (no fill)
  accent  a gold part, outlined in the edge colour
  gold    a gold line (no fill)
Colours are presentation attributes, no CSS, no currentColor: Qt's SVG renderer (SVG Tiny 1.2) supports those
only in part. viewBox 0 0 100 100, drawn at 320 px by default (about the PNGs' size), every piece standing on
its base, nothing past y 98 (a stroke there would be cut off).
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'ChessGui' / 'ChessGui' / 'pics' / 'pieces'
SIZE = 320
LETTERS = {'king': 'K', 'queen': 'Q', 'rook': 'R', 'bishop': 'B', 'knight': 'N', 'pawn': 'P'}


def diamond(cx, cy, rx, ry):
    return f'<path d="M{cx} {cy - ry} L{cx + rx} {cy} L{cx} {cy + ry} L{cx - rx} {cy} Z"/>'


def rrect(x1, y1, x2, y2, r):
    return f'<rect x="{x1}" y="{y1}" width="{x2 - x1}" height="{y2 - y1}" rx="{r}"/>'


def path(d):
    return f'<path d="{d}"/>'


# ── Obsidian ──────────────────────────────────────────────────────────────────────────────────────────

def hourglass(top, top_half, waist_y, waist_half, bottom_half, bottom=77):
    """A body from y top to bottom, flared at both ends, narrowest at waist_y."""
    l0, r0 = 50 - top_half, 50 + top_half
    lw, rw = 50 - waist_half, 50 + waist_half
    lb, rb = 50 - bottom_half, 50 + bottom_half
    mid1 = top + (waist_y - top) * 0.55
    mid2 = waist_y + (bottom - waist_y) * 0.6
    return path(f'M{l0} {top} C{lw - 1} {mid1} {lw} {waist_y - 4} {lw} {waist_y} '
                f'C{lw} {mid2} {lb + 6} {bottom - 4} {lb} {bottom} L{rb} {bottom} '
                f'C{rb - 6} {bottom - 4} {rw} {mid2} {rw} {waist_y} '
                f'C{rw} {waist_y - 4} {rw + 1} {mid1} {r0} {top} Z')


def cross_lines(top, top_half, waist_y, bottom_half, bottom=75):
    """The two curves that cross at the waist."""
    a, b = 50 - top_half + 2.5, 50 + top_half - 2.5
    c, d = 50 - bottom_half + 5, 50 + bottom_half - 5
    return [('line', path(f'M{a} {top + 2} Q{50 + 9} {waist_y} {c} {bottom}')),
            ('line', path(f'M{b} {top + 2} Q{50 - 9} {waist_y} {d} {bottom}'))]


OBSIDIAN_BASE = [
    ('body', rrect(29, 76, 71, 83, 2.5)),
    ('body', rrect(24, 82, 76, 89, 3)),
    ('body', rrect(19, 88, 81, 96, 3.5)),
]

OBSIDIAN = {
    'title': 'Obsidian',
    'palettes': {
        'w': {'body': '#f4ead7', 'edge': '#29262a', 'line': '#29262a', 'gold': '#a58b59'},
        'b': {'body': '#191a20', 'edge': '#0b0b0e', 'line': '#e8dfd0', 'gold': '#b8a67e'},
    },
    'widths': {'body': 2.2, 'line': 1.5, 'accent': 1.0, 'gold': 2.0},
    'pieces': {
        'king': [
            ('body', hourglass(35, 13, 57, 8.5, 20)),
            *cross_lines(35, 13, 57, 20),
            ('accent', diamond(50, 68, 2.6, 4.2)),
            ('body', rrect(32, 31, 68, 36, 2.5)),
            ('body', path('M35 31 Q34 24 28 16 Q37 21 42 21 Q47 19 50 15 Q53 19 58 21 Q63 21 72 16 '
                          'Q66 24 65 31 Z')),
            ('line', path('M38 28 Q44 25 50 22 Q56 25 62 28')),
            ('body', path('M50 2 L52.4 8 L57.5 10 L52.4 12 L50 18 L47.6 12 L42.5 10 L47.6 8 Z')),
            *OBSIDIAN_BASE,
        ],
        'queen': [
            ('body', hourglass(37, 12.5, 58, 8, 19.5)),
            *cross_lines(37, 12.5, 58, 19.5),
            ('accent', diamond(50, 68, 2.6, 4.2)),
            ('body', rrect(33, 33, 67, 38, 2.5)),
            ('body', path('M36 33 Q35 27 30 20 Q36 23 40 25 Q42 21 44 17 Q47 22 50 21 Q53 22 56 17 '
                          'Q58 21 60 25 Q64 23 70 20 Q65 27 64 33 Z')),
            ('line', path('M39 30 Q50 24 61 30')),
            ('body', '<circle cx="50" cy="15" r="4.6"/>'),
            *OBSIDIAN_BASE,
        ],
        'bishop': [
            ('body', hourglass(46, 11, 62, 7.5, 18.5)),
            *cross_lines(46, 11, 62, 18.5),
            ('accent', diamond(50, 69, 2.4, 3.8)),
            ('body', rrect(36, 43, 64, 48, 2.5)),
            ('body', rrect(39, 39, 61, 44, 2.2)),
            ('body', path('M50 5 C55 12 64 20 63 30 C62.5 36 57 40 50 40 C43 40 37.5 36 37 30 '
                          'C36 20 45 12 50 5 Z')),
            ('line', path('M50 17 C53.5 22 56 27 53 33 Q50 36 47 33 C44 27 46.5 22 50 17 Z')),
            *OBSIDIAN_BASE,
        ],
        'knight': [
            ('body', path('M30 77 C23 64 22 46 29 33 C33 25 39 19 45 16 L49 6 L54 15 '
                          'C62 17 70 24 76 32 C79 36 79.5 41 76 43.5 C72 46 66 44.5 62 44.5 '
                          'C58 46.5 55 50 55 55 C57 63 66 68 69 77 Z')),
            ('line', path('M38 24 C30 34 29 50 35 64')),              # the mane's sweep
            ('line', path('M44 20 C37 31 36 44 41 55')),
            ('line', path('M55 55 C49 60 48 68 53 75')),              # the neck's S
            ('line', path('M59 25.5 Q63 23 66 26 Q62 28 59 25.5 Z')),  # eye
            ('line', path('M73 37.5 Q74.5 36.5 75 38.5')),             # nostril
            ('line', path('M70 43.5 Q73 42.5 75 41')),                 # mouth
            *OBSIDIAN_BASE,
        ],
        'rook': [
            ('body', hourglass(30, 13, 54, 10.5, 19)),
            ('line', path('M44 33 C45 45 45 58 41 74')),
            ('line', path('M56 33 C55 45 55 58 59 74')),
            ('accent', diamond(50, 64, 2.6, 4.4)),
            ('body', rrect(34, 25, 66, 31, 2)),
            ('body', path('M33 11 H40.5 V16.5 H46 V11 H54 V16.5 H59.5 V11 H67 V25 H33 Z')),
            *OBSIDIAN_BASE,
        ],
        'pawn': [
            ('body', hourglass(44, 8.5, 59, 6.5, 17.5)),
            *cross_lines(44, 8.5, 59, 17.5),
            ('body', rrect(39, 39.5, 61, 44.5, 2.5)),
            ('body', '<circle cx="50" cy="29.5" r="9.5"/>'),
            *OBSIDIAN_BASE,
        ],
    },
}

# ── Solstice ──────────────────────────────────────────────────────────────────────────────────────────
# The original drawings with their faults fixed: each body now reaches down under the base (they ended
# 2-7 units above it), the knight's mane and the king's bars are gold lines (they were filled shapes), the
# king's cross reaches the crown, the queen's side gems sit on her crown's points, the rook's lowest line
# stays inside the body, and the base ends at y 97 (it reached the edge, where its stroke was cut off).

SOLSTICE_BASE = [
    ('body', path('M29 66 H71 L75 71 L70 76 H30 L25 71 Z')),
    ('body', path('M22 78 H78 L82 83 L77 88 H23 L18 83 Z')),
    ('body', path('M13 89 H87 L91 93.5 L86 97 H14 L9 93.5 Z')),
    ('accent', path('M50 79 L54 83 L50 87 L46 83 Z')),
]

SOLSTICE = {
    'title': 'Solstice',
    'palettes': {
        'w': {'body': '#f4ead7', 'edge': '#29262a', 'line': '#29262a', 'gold': '#ad9361'},
        'b': {'body': '#191a20', 'edge': '#f0e5d1', 'line': '#f0e5d1', 'gold': '#c5b28a'},
    },
    'widths': {'body': 2.4, 'line': 2.0, 'accent': 1.4, 'gold': 2.4},
    'pieces': {
        'king': [
            ('body', path('M36 29 Q27 22 22 34 Q20 42 31 47 L34 55 L31 68 H69 L66 55 L69 47 '
                          'Q80 42 78 34 Q73 22 64 29 L58 35 H42 Z')),
            ('gold', '<path stroke-width="4" d="M50 10 V34 M43 18 H57"/>'),
            ('gold', path('M40 48 H60 M36 56 H64')),
            *SOLSTICE_BASE,
        ],
        'queen': [
            ('body', path('M25 32 L37 44 L50 19 L63 44 L75 32 L69 55 L63 68 H37 L31 55 Z')),
            ('accent', path('M20 27 L25 22 L30 27 L25 32 Z M45 15 L50 10 L55 15 L50 20 Z '
                            'M70 27 L75 22 L80 27 L75 32 Z')),
            ('line', path('M34 49 H66 M40 57 H60')),
            *SOLSTICE_BASE,
        ],
        'bishop': [
            ('body', path('M50 14 C61 26 65 34 58 44 Q70 50 65 59 L61 68 H39 L35 59 Q30 50 42 44 '
                          'C35 34 39 26 50 14 Z')),
            ('accent', path('M50 23 Q45 31 50 38 Q55 31 50 23 Z')),
            ('line', path('M42 49 L58 49 M45 56 L55 56')),
            *SOLSTICE_BASE,
        ],
        'knight': [
            ('body', path('M31 68 L24 53 Q27 44 36 35 L31 22 L44 28 L55 18 Q67 26 72 39 L69 49 L61 51 '
                          'L58 45 L50 49 L57 59 L65 68 Z')),
            ('gold', path('M38 35 L45 40 L54 39 L49 45 L41 44 L34 53')),
            ('gold', path('M60 29 L64 35')),
            *SOLSTICE_BASE,
        ],
        'rook': [
            ('body', path('M25 25 H34 V17 H43 V25 H57 V17 H66 V25 H75 V39 L66 46 V68 H34 V46 L25 39 Z')),
            ('line', path('M33 39 H67 M38 46 H62 M37 55 H63 M37 62 H63')),
            *SOLSTICE_BASE,
        ],
        'pawn': [
            ('body', '<circle cx="50" cy="28" r="13"/>'),
            ('body', path('M40 40 H60 L65 52 L61 68 H39 L35 52 Z')),
            ('gold', path('M43 48 H57 M45 55 H55')),
            *SOLSTICE_BASE,
        ],
    },
}

SETS = {'obsidian': OBSIDIAN, 'solstice': SOLSTICE}


def styled(role, element, pal, widths):
    if role == 'body':
        attrs = (f'fill="{pal["body"]}" stroke="{pal["edge"]}" stroke-width="{widths["body"]}" '
                 'stroke-linejoin="round" stroke-linecap="round"')
    elif role == 'line':
        attrs = (f'fill="none" stroke="{pal["line"]}" stroke-width="{widths["line"]}" '
                 'stroke-linejoin="round" stroke-linecap="round"')
    elif role == 'accent':
        attrs = (f'fill="{pal["gold"]}" stroke="{pal["edge"]}" stroke-width="{widths["accent"]}" '
                 'stroke-linejoin="round"')
    else:  # gold
        width = '' if 'stroke-width=' in element else f'stroke-width="{widths["gold"]}" '
        attrs = (f'fill="none" stroke="{pal["gold"]}" {width}'
                 'stroke-linejoin="round" stroke-linecap="round"')
    tag = element.split(' ', 1)[0]
    return element.replace(tag + ' ', f'{tag} {attrs} ', 1)


def svg(design, side, name):
    pal = design['palettes'][side]
    title = f'{"White" if side == "w" else "Black"} {name} — {design["title"]}'
    body = '\n'.join(styled(role, el, pal, design['widths']) for role, el in design['pieces'][name])
    return (f'<svg xmlns="http://www.w3.org/2000/svg" version="1.2" baseProfile="tiny" '
            f'width="{SIZE}" height="{SIZE}" viewBox="0 0 100 100">\n<title>{title}</title>\n{body}\n</svg>\n')


def main():
    for set_id, design in SETS.items():
        folder = OUT / set_id
        folder.mkdir(parents=True, exist_ok=True)
        for side in ('w', 'b'):
            for name, letter in LETTERS.items():
                (folder / f'{side}{letter}.svg').write_text(svg(design, side, name), encoding='utf-8',
                                                            newline='\n')
        print('wrote', folder)


if __name__ == '__main__':
    main()
