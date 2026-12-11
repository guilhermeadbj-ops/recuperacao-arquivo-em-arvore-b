CC      ?= cc
CFLAGS  ?= -O2 -g
CFLAGS  += -std=gnu11 -Wall -Wextra -pthread
SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null || pkg-config --cflags sdl2 2>/dev/null)
SDL_LIBS   := $(shell sdl2-config --libs 2>/dev/null || pkg-config --libs sdl2 2>/dev/null)

PROF   = bmais.c pilha.c
BASE   = tabela.c bmais_cache.c raiz_util.c

all: recuperar achar_raiz player

recuperar: recuperar.c $(PROF) $(BASE)
	$(CC) $(CFLAGS) -o $@ $^

achar_raiz: achar_raiz.c raiz_util.c
	$(CC) $(CFLAGS) -o $@ $^

player: player.c video_btree.c $(BASE)
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -o $@ $^ $(SDL_LIBS) -lm

gerar_teste: gerar_teste.c $(PROF)
	$(CC) $(CFLAGS) -o $@ $^

teste_video: teste_video.c video_btree.c $(PROF) $(BASE)
	$(CC) $(CFLAGS) -o $@ $^

teste: gerar_teste teste_video recuperar achar_raiz
	sh teste.sh

clean:
	rm -f recuperar achar_raiz player gerar_teste teste_video *.o
	rm -rf teste_tmp
