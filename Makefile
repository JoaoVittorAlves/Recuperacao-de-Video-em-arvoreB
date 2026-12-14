CC       = gcc
CFLAGS  ?= -Wall -Wextra -std=c11 -O2
# "=" (e nao ":="): sdl2-config so e chamado ao compilar o player, entao "make recuperar" funciona sem SDL.
SDL      = $(shell sdl2-config --cflags --libs)
ARV     := bmais.c pilha.c

all: recuperar player_bmais gerar_teste

recuperar: recuperar.c $(ARV) bmais.h pilha.h
	$(CC) $(CFLAGS) recuperar.c $(ARV) -o $@

player_bmais: player_bmais.c $(ARV) bmais.h pilha.h
	$(CC) $(CFLAGS) player_bmais.c $(ARV) $(SDL) -o $@

gerar_teste: gerar_teste.c $(ARV) bmais.h pilha.h
	$(CC) $(CFLAGS) gerar_teste.c $(ARV) -o $@

clean:
	rm -f recuperar player_bmais gerar_teste *.exe
