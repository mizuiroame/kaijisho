# Host builds of the tests, in the kaijisho-host image (sh tools/run.sh make -C tests run).
#   run       unit tests with the fixture databases (ASan and UBSan)
#   tsan      the same under ThreadSanitizer
#   pytest    the converter's
#   real      against the real databases of ../data/out
#   perf      times and reads of the real databases
#   names-perf  the same for proper-name searches (NAMES=the names database, the newest in ../data/out by default)
#   fuzz      damaged databases
#   hand      how well writing is recognized (KIND=synthetic or tomoe)
#   apkg      the favorites' deck opened with Python (and with Anki where it's installed: the kaicards-host image)
CC      ?= gcc
SRC     := ../source
TP      := ../third_party
OBJDIR  := build
SAN     := -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
# SQLite as on the console: KaiJisho's own VFS (kd_vfs.c), no threads, temporary tables in memory.
SQLITE_FLAGS := -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_LOAD_EXTENSION \
                -DSQLITE_OMIT_WAL -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_ENABLE_FTS5
INC     := -I$(SRC) -I$(TP) -I$(TP)/sqlite
WARN    := -std=gnu11 -Wall -Wextra -Wshadow -pthread -fwrapv
CFLAGS  := $(WARN) -g -O1 $(INC)
LIBS    := -lzstd -ljansson -pthread -lm
CORE    := $(addprefix $(SRC)/,update.c updaterelease.c kd_text.c kd_kana.c kd_deinflect.c kd_vfs.c kd_db.c kd_reader.c kd_entry.c kd_kanji.c \
                               kd_search.c kd_gloss.c kd_hand.c kd_worker.c kd_files.c wordlist.c prefs.c applog.c \
                               kd_sha256.c datarelease.c datawrite.c kd_sha1.c kd_zip.c apkg.c kd_names.c)
TESTS   := test_main.c test_words.c test_data.c test_vfs.c test_app.c test_hand.c test_update.c test_download.c test_apkg.c test_names.c
WRAP    := -Wl,--wrap=read,--wrap=write,--wrap=lseek,--wrap=fsync,--wrap=ftruncate,--wrap=fstat
HEADERS := $(wildcard $(SRC)/*.h) check.h
NOASLR  := setarch $$(uname -m) -R
DATE    ?= 20261201
REAL    := ../data/out

.PHONY: run tsan pytest real perf names-perf fuzz hand copycheck apkg

# COPY: the folder with what goes in sdmc:/switch; NRO: the .nro's path in it.
copycheck: copycheck.c $(OBJDIR)/sqlite_fast.o
	$(CC) $(CFLAGS) copycheck.c $(SRC)/approot.c $(CORE) $(OBJDIR)/sqlite_fast.o -o $(OBJDIR)/copycheck $(LIBS)
	$(OBJDIR)/copycheck $(COPY) $(NRO)

hand: $(OBJDIR)/hand_cli
	python3 -I test_hand.py $(OBJDIR)/hand_cli $(REAL)/kd2-core-$(DATE).db ../data/dl $(or $(KIND),synthetic) $(SEED)

run: $(OBJDIR)/test_main $(OBJDIR)/fixtures/kd2-core-20261201.db
	cd $(OBJDIR) && $(NOASLR) ./test_main
	cd $(OBJDIR) && gcovr -r ../.. --object-directory . --filter '../../source/' --txt 2>/dev/null | tail -20

tsan: $(OBJDIR)/test_tsan $(OBJDIR)/fixtures/kd2-core-20261201.db
	cd $(OBJDIR) && $(NOASLR) ./test_tsan

pytest: $(OBJDIR)/fixtures/kd2-core-20261201.db
	cd .. && python3 -I -m pytest -q -p no:cacheprovider tests --cov=tools --cov-report=term | tail -30

real: $(OBJDIR)/kd_cli
	python3 -I test_real.py $(OBJDIR)/kd_cli ../data/dl $(REAL) $(DATE)

perf: $(OBJDIR)/perf
	$(OBJDIR)/perf $(REAL)/kd2-core-$(DATE).db

fuzz: $(OBJDIR)/fuzz_db $(OBJDIR)/fixtures/kd2-core-20261201.db
	cd $(OBJDIR) && $(NOASLR) ./fuzz_db $(or $(SECONDS),120)

$(OBJDIR)/fixtures/kd2-core-20261201.db: make_fixture.py ../tools/build_db.py $(wildcard ../tools/kdb/*.py)
	@mkdir -p $(OBJDIR)/fixtures
	python3 -I make_fixture.py $(OBJDIR)/fixtures > $(OBJDIR)/fixtures/log.txt

$(OBJDIR)/sqlite_%.o: $(TP)/sqlite/sqlite3.c
	@mkdir -p $(OBJDIR)
	$(CC) -g -O1 $(SQLITE_FLAGS) $(if $(filter san,$*),$(SAN)) $(if $(filter tsan,$*),-fsanitize=thread) \
		$(if $(filter fast,$*),-O2) -c $< -o $@

$(OBJDIR)/test_main: $(TESTS) $(CORE) $(HEADERS) $(OBJDIR)/sqlite_san.o
	cd $(OBJDIR) && $(CC) $(WARN) -g -O1 $(addprefix -I../,$(SRC) $(TP) $(TP)/sqlite) -I.. $(SAN) --coverage \
		$(addprefix ../,$(TESTS) $(CORE)) sqlite_san.o -o test_main $(WRAP) $(LIBS)

$(OBJDIR)/test_tsan: $(TESTS) $(CORE) $(HEADERS) $(OBJDIR)/sqlite_tsan.o
	$(CC) $(CFLAGS) -fsanitize=thread $(TESTS) $(CORE) $(OBJDIR)/sqlite_tsan.o -o $@ $(WRAP) $(LIBS)

$(OBJDIR)/kd_cli: kd_cli.c $(CORE) $(HEADERS) $(OBJDIR)/sqlite_fast.o
	$(CC) $(CFLAGS) -O2 kd_cli.c $(CORE) $(OBJDIR)/sqlite_fast.o -o $@ $(LIBS)

names-perf: $(OBJDIR)/names_perf
	$(OBJDIR)/names_perf $(or $(NAMES),$(lastword $(sort $(wildcard $(REAL)/kd2-names-*.db))))

$(OBJDIR)/names_perf: names_perf.c $(CORE) $(HEADERS) $(OBJDIR)/sqlite_fast.o
	$(CC) $(CFLAGS) -O2 names_perf.c $(CORE) $(OBJDIR)/sqlite_fast.o -o $@ $(LIBS)

$(OBJDIR)/perf: perf.c ../sdtest/source/bench.c $(CORE) $(HEADERS) $(OBJDIR)/sqlite_fast.o
	$(CC) $(CFLAGS) -O2 -I../sdtest/source perf.c ../sdtest/source/bench.c $(CORE) $(OBJDIR)/sqlite_fast.o -o $@ $(LIBS)

$(OBJDIR)/hand_cli: hand_cli.c $(CORE) $(HEADERS) $(OBJDIR)/sqlite_fast.o
	$(CC) $(CFLAGS) -O2 hand_cli.c $(CORE) $(OBJDIR)/sqlite_fast.o -o $@ $(LIBS)

apkg: $(OBJDIR)/apkg_cli
	$(NOASLR) python3 -I apkg_check.py $(OBJDIR)/apkg_cli $(OBJDIR)/apkg_check

$(OBJDIR)/apkg_cli: apkg_cli.c $(SRC)/apkg.c $(SRC)/kd_sha1.c $(SRC)/kd_zip.c $(SRC)/kd_vfs.c $(HEADERS) $(OBJDIR)/sqlite_san.o
	$(CC) $(CFLAGS) $(SAN) apkg_cli.c $(SRC)/apkg.c $(SRC)/kd_sha1.c $(SRC)/kd_zip.c $(SRC)/kd_vfs.c $(SRC)/applog.c $(OBJDIR)/sqlite_san.o -o $@ -lm -pthread

$(OBJDIR)/fuzz_db: fuzz_db.c $(CORE) $(HEADERS) $(OBJDIR)/sqlite_san.o
	$(CC) $(CFLAGS) $(SAN) fuzz_db.c $(CORE) $(OBJDIR)/sqlite_san.o -o $@ $(LIBS)
