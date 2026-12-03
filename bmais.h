#ifndef BMAIS_SEM_CABECALHO_H
#define BMAIS_SEM_CABECALHO_H

#include <stdbool.h>
#include <stdio.h>

#define BMAIS_MAX 100

typedef struct {
    int chave;
    unsigned char dados[1024];
    int tamanhoDados;
} tItem;

typedef struct {
    FILE *dados;
    FILE *arquivo_raiz;
    char nome_dados[260];
    int raiz;
    void *cache_folha;   /* ultima folha lida (uso interno de bmais_buscar) */
    int cache_num;       /* numero da pagina em cache, ou -1 */
} BMais;

bool bmais_abrir(BMais *arvore, const char *dados, const char *raiz);
/* Abre em modo somente leitura ("rb"): nunca cria nem trunca arquivos. */
bool bmais_abrir_leitura(BMais *arvore, const char *dados, const char *raiz);
void bmais_fechar(BMais *arvore);
bool bmais_limpar(BMais *arvore);

bool bmais_inserir(BMais *arvore, tItem item);
bool bmais_remover(BMais *arvore, int chave);
bool bmais_buscar(BMais *arvore, int chave, tItem *item);

#endif
