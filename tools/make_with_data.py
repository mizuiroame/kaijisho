# SPDX-License-Identifier: AGPL-3.0-or-later
"""KaiJisho-with-data.zip for Brewstore: the data zip without its kaijisho/ folder, and KaiJisho.nro first.

    python3 -I tools/make_with_data.py release/kaijisho-data2-DATE.zip KaiJisho.nro release/KaiJisho-with-data.zip
"""
import sys
import zipfile

DATE = (2026, 1, 1, 0, 0, 0)
TOP = "kaijisho/"


def add(z: zipfile.ZipFile, name: str, data: bytes) -> None:
    info = zipfile.ZipInfo(name, DATE)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o644 << 16
    z.writestr(info, data)


def main() -> None:
    data_zip, nro, out = sys.argv[1:4]
    with zipfile.ZipFile(data_zip) as src, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        with open(nro, "rb") as f:
            add(z, "KaiJisho.nro", f.read())
        for item in src.infolist():
            if not item.filename.startswith(TOP):
                raise ValueError(item.filename)
            add(z, item.filename[len(TOP):], src.read(item))


if __name__ == "__main__":
    main()
