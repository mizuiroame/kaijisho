#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes source/tagnames.c from tag_texts.py:  python3 -I tools/make_tags.py > source/tagnames.c"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import tag_texts  # noqa: E402

TOP = """// SPDX-License-Identifier: AGPL-3.0-or-later
// Made by tools/make_tags.py from tools/tag_texts.py - don't edit.
#include "tagnames.h"

#include <string.h>

#include "lang.h"

typedef struct {
    const char *code, *name;
} Named;

"""
BOTTOM = """
static const char *find(const Named *names, size_t count, const char *code)
{
    for (size_t i = 0; i < count; i++)
        if (strcmp(names[i].code, code) == 0)
            return T(names[i].name);
    return NULL;
}

const char *tagName(const char *code, const char *other)
{
    const char *name = find(TAGS, sizeof(TAGS) / sizeof(TAGS[0]), code);
    return name ? name : other;
}

const char *transformName(const char *transform)
{
    const char *name = find(TRANSFORMS, sizeof(TRANSFORMS) / sizeof(TRANSFORMS[0]), transform);
    return name ? name : transform;
}
"""


def table(name: str, names: dict[str, tuple[str, str]]) -> str:
    rows = "".join(f'    {{"{code}", N_("{english}")}},\n' for code, (english, _) in names.items())
    return f"static const Named {name}[] = {{\n{rows}}};\n"


def main() -> None:
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    sys.stdout.write(TOP + table("TAGS", tag_texts.TAGS) + "\n" + table("TRANSFORMS", tag_texts.TRANSFORMS) + BOTTOM)


if __name__ == "__main__":
    main()
