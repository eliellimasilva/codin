# Codin - editor de codigo portatil para Windows
# Compilacao cruzada (Linux -> Windows) ou nativa com MinGW-w64.

CC      = x86_64-w64-mingw32-gcc
WINDRES = x86_64-w64-mingw32-windres

CFLAGS  := -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows
LDFLAGS := -municode -mwindows -static -static-libgcc -s
LIBS    := -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -luuid -luser32 -lkernel32

SRC := src/main.c src/syntax.c src/config.c src/tree.c
OBJ := $(SRC:.c=.o)
RES := build/app.res
OUT := build/Codin.exe

all: $(OUT)

build:
	mkdir -p build

$(RES): src/app.rc src/resource.h src/app.manifest docs/codin.ico | build
	$(WINDRES) -I src -I docs --codepage=65001 src/app.rc -O coff -o $@

src/%.o: src/%.c src/resource.h src/syntax.h src/config.h src/tree.h
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT): $(OBJ) $(RES) | build
	$(CC) $(OBJ) $(RES) -o $@ $(LDFLAGS) $(LIBS)

clean:
	rm -f src/*.o build/app.res

distclean: clean
	rm -rf build

.PHONY: all clean distclean
