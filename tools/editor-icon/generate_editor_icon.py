# Writes resources/editor-icon.svg, TextFileEditor's window icon: a page with a pencil.
# The pencil is drawn bold, with an outline and few flat parts, to stay legible at 16 to 24 px.
import math
import pathlib

OUTPUT = pathlib.Path(__file__).resolve().parents[2] / "resources" / "editor-icon.svg"

# The pencil in local coordinates: vertical, tip down, then rotated 45 degrees and moved onto the page's lower right
ORIGIN = (41.0, 42.0)
ANGLE = math.radians(45)
HALF = 7.0  # half the body width
OUTLINE = 4.0  # stroke width of the silhouette, half of it outside the parts

def place(points):
    c, s = math.cos(ANGLE), math.sin(ANGLE)
    return [(ORIGIN[0] + x * c - y * s, ORIGIN[1] + x * s + y * c) for x, y in points]

def eraser_points():
    return [(-HALF, -16), (-HALF, -19.5), (-HALF + 2.5, -22), (HALF - 2.5, -22), (HALF, -19.5), (HALF, -16)]

SILHOUETTE = place([(-HALF, 10), (-HALF, -19.5), (-HALF + 2.5, -22), (HALF - 2.5, -22), (HALF, -19.5), (HALF, 10), (0, 22)])
PARTS = [
    ("#f28da1", place(eraser_points())),
    ("#c9d0d8", place([(-HALF, -16), (HALF, -16), (HALF, -12), (-HALF, -12)])),
    ("#ffcc3d", place([(-HALF, -12), (0, -12), (0, 10), (-HALF, 10)])),
    ("#e8960c", place([(0, -12), (HALF, -12), (HALF, 10), (0, 10)])),
    ("#f6d9a9", place([(-HALF, 10), (HALF, 10), (0, 22)])),
    ("#2f3640", place([(-2.9, 17), (2.9, 17), (0, 22)])),
]
OUTLINE_COLOR = "#3d2e0c"

PAGE_SVG = """  <path d="M13 4h25l15 15v39a3 3 0 0 1-3 3H13a3 3 0 0 1-3-3V7a3 3 0 0 1 3-3z" fill="#ffffff" stroke="#55606e" stroke-width="2.5" stroke-linejoin="round"/>
  <path d="M38 4v12a3 3 0 0 0 3 3h12" fill="#dde3ea" stroke="#55606e" stroke-width="2.5" stroke-linejoin="round"/>
  <path d="M17 26h20M17 33h24M17 40h13" fill="none" stroke="#8d99a8" stroke-width="3" stroke-linecap="round"/>
"""

def path_data(points):
    return "M" + " ".join(f"{x:.2f} {y:.2f}" for x, y in points) + "z"

svg_lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">', PAGE_SVG.rstrip("\n")]
svg_lines.append(f'  <path d="{path_data(SILHOUETTE)}" fill="{OUTLINE_COLOR}" stroke="{OUTLINE_COLOR}" stroke-width="{OUTLINE}" stroke-linejoin="round"/>')
for color, points in PARTS:
    svg_lines.append(f'  <path d="{path_data(points)}" fill="{color}"/>')
svg_lines.append("</svg>")
svg = "\n".join(svg_lines) + "\n"
OUTPUT.write_text(svg, encoding="utf-8", newline="\n")
