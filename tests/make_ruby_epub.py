#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""A small EPUB with furigana in the ways books write it: make_ruby_epub.py OUT.epub"""
import sys
import zipfile

CONTAINER = ('<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
             '<rootfiles><rootfile full-path="c.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
OPF = ('<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="i">'
       '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="i">x</dc:identifier><dc:title>x</dc:title>'
       '<dc:language>ja</dc:language></metadata><manifest><item id="a" href="a.xhtml" '
       'media-type="application/xhtml+xml"/></manifest><spine><itemref idref="a"/></spine></package>')
PAGE = """<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml" xml:lang="ja"><head><title>x</title>
</head><body><p>普通の文です。</p>
<p>これは<ruby>漢字<rt>かんじ</rt></ruby>を<ruby>読<rt>よ</rt></ruby>む。</p>
<p>これは<ruby>漢<rp>(</rp><rt>かん</rt><rp>)</rp>字<rp>(</rp><rt>じ</rt><rp>)</rp></ruby>です。</p>
<p>これは<ruby><rb>東京</rb><rt>とうきょう</rt></ruby>です。</p>
<p>文の前<ruby>漢字<rt style="font-size:50%">かんじ</rt></ruby>文の後</p></body></html>"""


def main() -> None:
    with zipfile.ZipFile(sys.argv[1], "w") as z:
        z.writestr("mimetype", "application/epub+zip")
        z.writestr("META-INF/container.xml", CONTAINER)
        z.writestr("c.opf", OPF)
        z.writestr("a.xhtml", PAGE)


if __name__ == "__main__":
    main()
