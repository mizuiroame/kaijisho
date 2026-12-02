# Renders KaiJisho's screens on the PC and checks every control, in the kaijisho-host image:
#   sh tools/run.sh make -C tests/preview
# With the real databases of data/out and a Japanese font of the PC's (KAIJISHO_CJK_FONT, never added to the
# repository) when it's mounted: see tools/preview.sh. Writes build/shots/*.png.
CC      ?= gcc
SRC     := ../../source
TP      := ../../third_party
OUT     := build
DATA    := $(abspath ../../data/out)
SQLITE_FLAGS := -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_LOAD_EXTENSION \
                -DSQLITE_OMIT_WAL -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_ENABLE_FTS5
SAN     := -fsanitize=address,undefined -fno-sanitize-recover=undefined
WARN    := -std=gnu11 -O2 -g -Wall -Wextra -Wshadow -pthread -fwrapv
CFLAGS  := $(WARN) $(SAN) -DKAIJISHO_VERSION=\"preview\" -I$(SRC) -I$(TP) -I$(TP)/sqlite -I$(OUT)
CORE    := kd_text.c kd_kana.c kd_deinflect.c kd_vfs.c kd_db.c kd_reader.c kd_entry.c kd_kanji.c kd_search.c kd_gloss.c kd_hand.c \
           kd_worker.c kd_names.c kd_files.c wordlist.c prefs.c applog.c tagnames.c
UI_SRC  := gfx.c font.c image_impl.c lang.c languages.c notice.c touch.c kinetic.c input.c util.c approot.c theme.c \
           ui.c ui_common.c ui_buttons.c ui_hit.c ui_notice.c ui_brand.c ui_text.c ui_list.c ui_word.c ui_kanji.c ui_panels.c \
           app.c app_lists.c app_search.c app_page.c app_kanji.c app_draw.c app_panels.c app_update.c app_data.c app_deck.c update.c datarelease.c apkg.c kd_sha1.c kd_zip.c
EMBED   := $(OUT)/font_regular_ttf.c $(OUT)/font_bold_ttf.c $(OUT)/about_icon_png.c $(OUT)/brand_seal_png.c \
           $(OUT)/brand_word_png.c $(addprefix $(OUT)/lang_,$(addsuffix _txt.c,de es fr it ja ko pt zh))
SOURCES := preview.c preview_data.c preview_deck.c preview_names.c host_stubs.c font_system_host.c $(addprefix $(SRC)/,$(CORE) $(UI_SRC))

.PHONY: run

run: $(OUT)/preview
	mkdir -p $(OUT)/shots
	cd $(OUT) && setarch $$(uname -m) -R timeout 2700 ./preview shots $(DATA)
	python3 topng.py $(OUT)/shots

$(OUT)/%_ttf.c: ../../assets/%.ttf embed.py
	python3 embed.py $< $(OUT) $*_ttf

$(OUT)/%_png.c: ../../assets/%.png embed.py
	python3 embed.py $< $(OUT) $*_png

$(OUT)/lang_%_txt.c: ../../assets/lang_%.txt embed.py
	python3 embed.py $< $(OUT) lang_$*_txt

$(OUT)/sqlite3.o: $(TP)/sqlite/sqlite3.c
	@mkdir -p $(OUT)
	$(CC) -O1 -g $(SQLITE_FLAGS) -c $< -o $@

# The libraries' own code, not checked for shadowed names.
$(OUT)/image_impl.o: $(SRC)/image_impl.c
	@mkdir -p $(OUT)
	$(CC) -O2 -g -std=gnu11 $(SAN) -I$(SRC) -I$(TP) -c $< -o $@

$(OUT)/preview: $(SOURCES) $(wildcard $(SRC)/*.h) $(EMBED) $(OUT)/sqlite3.o $(OUT)/image_impl.o
	$(CC) $(CFLAGS) $(filter-out %image_impl.c,$(SOURCES)) $(EMBED) $(OUT)/sqlite3.o $(OUT)/image_impl.o -o $@ -lzstd -ljansson -lm -pthread
