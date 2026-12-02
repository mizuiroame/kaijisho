// Host stand-in for source/font_system.c. The console provides CJK fonts at
// run time; for previews, KAIJISHO_CJK_FONT may name local TTF/TTC/OTF files,
// separated by ':' in the console's order (Japanese, Chinese, Korean). They
// are read here and never added to the repository.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font_system.h"

#define FONTS_MAX 4

static unsigned char *g_data[FONTS_MAX];

static unsigned char *readAll(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long length = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = length > 0 ? malloc((size_t)length) : NULL;
    size_t got = data ? fread(data, 1, (size_t)length, f) : 0;
    fclose(f);
    if (!data || got != (size_t)length) {
        free(data);
        return NULL;
    }
    *size = got;
    return data;
}

int fontSystemLoad(FontBlob *out, int max)
{
    const char *list = getenv("KAIJISHO_CJK_FONT");
    int count = 0;
    while (list && *list && count < max && count < FONTS_MAX) {
        char path[512];
        size_t length = strcspn(list, ":");
        snprintf(path, sizeof(path), "%.*s", (int)length, list);
        list += length + (list[length] == ':');
        size_t size = 0;
        unsigned char *data = path[0] ? readAll(path, &size) : NULL;
        if (data) {
            g_data[count] = data;
            out[count++] = (FontBlob){data, size};
        }
    }
    return count;
}

void fontSystemUnload(void)
{
    for (int i = 0; i < FONTS_MAX; i++) {
        free(g_data[i]);
        g_data[i] = NULL;
    }
}
