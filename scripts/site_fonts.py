"""Subset the app fonts to the characters the site needs and write WOFF files.

usage: python3 scripts/site_fonts.py <repo root>（scripts/pages.sh が公開前に実行する）
Text = every character of site/*.html + ASCII + kana + common JP punctuation.
"""
import glob
import os
import shutil
import sys
import tempfile

from fontTools import subset
from fontTools.ttLib import TTFont

root = sys.argv[1]
site = os.path.join(root, "site")
out_dir = os.path.join(site, "fonts")
os.makedirs(out_dir, exist_ok=True)

chars = set()
for path in glob.glob(os.path.join(site, "*.html")):
    with open(path, encoding="utf-8") as f:
        chars.update(f.read())
chars.update(chr(c) for c in range(0x20, 0x7F))
chars.update(chr(c) for c in range(0x3000, 0x3040))  # JP punctuation
chars.update(chr(c) for c in range(0x3041, 0x3097))  # hiragana
chars.update(chr(c) for c in range(0x30A0, 0x3100))  # katakana
chars.update(chr(c) for c in range(0xFF01, 0xFF5F))  # fullwidth forms
chars.update("→←↑↓·…—–“”‘’™©®")
text = "".join(sorted(c for c in chars if c.isprintable()))

for name in ["MPLUS1p-Medium", "MPLUS1p-Bold", "DotGothic16-Regular"]:
    src = os.path.join(root, "Resources", "fonts", name + ".ttf")
    opts = subset.Options()
    opts.flavor = "woff"
    opts.layout_features = ["*"]
    opts.name_IDs = ["*"]
    opts.name_languages = ["*"]
    opts.notdef_outline = True
    font = TTFont(src)
    sub = subset.Subsetter(opts)
    sub.populate(text=text)
    sub.subset(font)
    dst = os.path.join(out_dir, name + ".woff")
    fd, tmp = tempfile.mkstemp(dir=out_dir, suffix=".tmp")
    os.close(fd)
    font.flavor = "woff"
    font.save(tmp)
    os.replace(tmp, dst)
    print(name, os.path.getsize(dst))

shutil.copyfile(os.path.join(root, "Resources", "fonts", "OFL.txt"), os.path.join(out_dir, "OFL.txt"))
