// How MuPDF gives the text of an EPUB with furigana (phase 0): each line's characters with their size and
// place, and the same without the small ones. For KaiReader's popup. probe_furigana FILE.epub [CSS]
#include <mupdf/fitz.h>
#include <stdio.h>
#include <stdlib.h>

#define RUBY_RATIO 0.75f  // Smaller than this of the line's biggest letter: furigana.

static void printLine(const fz_stext_line *line, float smallest)
{
    for (const fz_stext_char *ch = line->first_char; ch; ch = ch->next) {
        char bytes[FZ_UTFMAX + 1] = "";
        fz_runetochar(bytes, ch->c);
        if (ch->size >= smallest)
            printf("%s", bytes);
    }
}

int main(int argc, char **argv)
{
    fz_context *ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    fz_document *doc = NULL;
    fz_stext_page *page = NULL;
    if (argc < 2 || !ctx)
        return 2;
    fz_var(doc);
    fz_var(page);
    fz_try(ctx)
    {
        fz_register_document_handlers(ctx);
        if (argc > 2)
            fz_set_user_css(ctx, argv[2]);
        doc = fz_open_document(ctx, argv[1]);
        fz_layout_document(ctx, doc, 600, 800, 24);
        page = fz_new_stext_page_from_page_number(ctx, doc, 0, NULL);
        for (fz_stext_block *b = page->first_block; b; b = b->next)
            for (fz_stext_line *l = b->type == FZ_STEXT_BLOCK_TEXT ? b->u.t.first_line : NULL; l; l = l->next) {
                float biggest = 0, least = 1000;
                for (fz_stext_char *ch = l->first_char; ch; ch = ch->next) {
                    biggest = ch->size > biggest ? ch->size : biggest;
                    least = ch->size < least ? ch->size : least;
                }
                printf("sizes %.1f to %.1f, top %.1f: ", least, biggest, l->bbox.y0);
                printLine(l, 0);
                printf("   | without small: ");
                printLine(l, biggest * RUBY_RATIO);
                printf("\n");
            }
    }
    fz_always(ctx)
    {
        fz_drop_stext_page(ctx, page);
        fz_drop_document(ctx, doc);
    }
    fz_catch(ctx)
    {
        fprintf(stderr, "%s\n", fz_caught_message(ctx));
        return 1;
    }
    fz_drop_context(ctx);
    return 0;
}
