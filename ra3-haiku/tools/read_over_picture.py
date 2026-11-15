"""Reads the Paint canvas of this session from an index on, as the tablet answers it, and draws
the ink over the picture that was placed there, so that marks made on a picture can be read.
Usage: read_over_picture.py <from index> <picture file> <out png> [<out json>]"""
import json
import os
import sys

sys.path.insert(0, os.path.expanduser('~/.claude/skills/proposal'))
import tablet  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402


def colour_of(stroke):
    c = stroke.get('color') or '000000'
    return tuple(int(c[i:i + 2], 16) for i in (0, 2, 4))


def main():
    start, picture_file, out = int(sys.argv[1]), sys.argv[2], sys.argv[3]
    session = os.environ['CLAUDE_CODE_BRIDGE_SESSION_ID']
    port = tablet._port_t(False, None)
    try:
        answer = tablet._ask_json(port, 'canvas %s paint %d' % (session, start))
    finally:
        port.close()
    if len(sys.argv) > 4:
        json.dump(answer, open(sys.argv[4], 'w'))

    strokes = answer['strokes']
    pictures = [s for s in strokes if 'xy' not in s and 'fill' not in s]
    print('items', len(strokes), 'of which pictures', len(pictures))
    for p in pictures:
        print('picture item:', {k: v for k, v in p.items() if not isinstance(v, (list, dict))})
    print('keys of a stroke:', sorted(strokes[-1].keys()))

    placed = pictures[0]['picture']
    px, py, pw, ph = placed['x'], placed['y'], placed['w'], placed['h']
    rows = [y for s in strokes if s.get('xy') for y in s['xy'][1::2]] + [py, py + ph]
    x0, y0 = 0, min(rows) - 20
    width, height = 1620, max(rows) - min(rows) + 40
    canvas = Image.new('RGB', (width, height), (255, 255, 255))
    shot = Image.open(picture_file).convert('RGB').resize((pw, ph), Image.LANCZOS)
    canvas.paste(shot, (px - x0, py - y0))
    draw = ImageDraw.Draw(canvas)
    drawn = 0
    for s in strokes:
        xy = s.get('xy')
        if not xy:
            continue
        points = [(xy[i] - x0, xy[i + 1] - y0) for i in range(0, len(xy) - 1, 2)]
        if not any(0 <= y < height for _, y in points):
            continue
        thickness = max(2, int(round(s.get('width', s.get('w', 3)))))
        if len(points) == 1:
            points = points * 2
        draw.line(points, fill=colour_of(s), width=thickness, joint='curve')
        drawn += 1
    canvas.save(out)
    ys = [xy for s in strokes if s.get('xy') for xy in s['xy'][1::2]]
    print('drew %d strokes; ink rows %d to %d; picture rows %d to %d' % (
        drawn, min(ys), max(ys), py, py + ph))


main()
