CC      := gcc
CFLAGS  := -O2 -Wall -Wextra
TRACE   ?= dados.txt

ifeq ($(OS),Windows_NT)
EXE := .exe
RUN_PREFIX :=
else
EXE :=
RUN_PREFIX := ./
endif

all: simula_cache$(EXE) experimentos$(EXE)

simula_cache$(EXE): simula_cache.c
	$(CC) $(CFLAGS) -o $@ $<

experimentos$(EXE): experimentos.c
	$(CC) $(CFLAGS) -o $@ $<

run: all
	$(RUN_PREFIX)experimentos$(EXE) $(TRACE)

clean:
	rm -f simula_cache simula_cache.exe experimentos experimentos.exe *.o
