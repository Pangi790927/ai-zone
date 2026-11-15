"""Sends a picture to the Paint of this session on the tablet, through the tablet's `picture`
call (page | put <name> <offset> <base64> | place <name>), over the connection class of the
proposal skill's tablet.py. Usage: send_picture.py <image file>"""
import base64
import hashlib
import io
import os
import sys

sys.path.insert(0, os.path.expanduser('~/.claude/skills/proposal'))
import tablet  # noqa: E402
from PIL import Image  # noqa: E402

CHUNK = 12000


def main():
    session = os.environ['CLAUDE_CODE_BRIDGE_SESSION_ID']
    port = tablet._port_t(False, None)
    try:
        page = tablet._ask_json(port, 'picture %s page' % session)
        print('page', page)
        picture = Image.open(sys.argv[1]).convert('RGB')
        width = int(page['width'])
        if picture.width > width:
            height = round(picture.height * width / picture.width)
            picture = picture.resize((width, height), Image.LANCZOS)
        packed = io.BytesIO()
        picture.save(packed, 'PNG', optimize=True)
        data = packed.getvalue()
        name = hashlib.sha1(data).hexdigest()[:16] + '.png'
        print('sending %s: %d x %d, %d bytes' % (name, picture.width, picture.height, len(data)))
        for offset in range(0, len(data), CHUNK):
            chunk = base64.b64encode(data[offset:offset + CHUNK]).decode('ascii')
            tablet._ask_json(port, 'picture %s put %s %d %s' % (session, name, offset, chunk))
        print('placed', tablet._ask_json(port, 'picture %s place %s' % (session, name)))
    finally:
        port.close()


main()
