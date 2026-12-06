# -*- coding: utf-8 -*-
"""Build the Windows icon (ats.ico) from the original ATS logo (ats_logo.png).

Usage:  python tools/make_logo.py

Output:
  app/GpcWorkstation/ats.ico   multi-size Windows icon -> EXE icon + window icon

The application logo itself is unchanged (ats_logo.png); only the icon file is
derived from it, so program and header always show the same mark.
"""
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.dirname(HERE)
APP = os.path.join(BASE, 'app', 'GpcWorkstation')


def main():
    logo = Image.open(os.path.join(BASE, 'ats_logo.png')).convert('RGBA')
    print('ats_logo.png', logo.size)

    size = 256
    canvas = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    scaled = logo.resize((size, size), Image.LANCZOS)
    canvas.paste(scaled, (0, 0), scaled)

    os.makedirs(APP, exist_ok=True)
    ico = os.path.join(APP, 'ats.ico')
    canvas.save(ico, sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print('ats.ico', os.path.getsize(ico), 'bytes')


if __name__ == '__main__':
    main()
