// Writes an .apkg from the lines of stdin, "entry<TAB>word<TAB>reading<TAB>meaning", for apkg_check.py:
//   apkg_cli out.apkg < words.tsv
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apkg.h"

#define LINE_MAX_BYTES 2048
#define NOTES_MAX 6000

int main(int argc, char **argv)
{
    static char lines[NOTES_MAX][LINE_MAX_BYTES];
    static ApkgNote notes[NOTES_MAX];
    int count = 0;
    if (argc != 2)
        return 2;
    while (count < NOTES_MAX && fgets(lines[count], LINE_MAX_BYTES, stdin)) {
        char *line = lines[count], *fields[4] = {line, NULL, NULL, NULL};
        line[strcspn(line, "\n")] = 0;
        for (int i = 1; i < 4 && fields[i - 1]; i++) {
            char *tab = strchr(fields[i - 1], '\t');
            if (tab)
                *tab = 0;
            fields[i] = tab ? tab + 1 : NULL;
        }
        if (!fields[3])
            continue;
        notes[count] = (ApkgNote){atoi(fields[0]), fields[1], fields[2], fields[3]};
        count++;
    }
    return apkgWrite(argv[1], notes, count, 1764680000000ll) ? 0 : 1;
}
