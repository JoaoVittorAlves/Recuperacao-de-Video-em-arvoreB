/* Gera uma arvore B+ de teste a partir de um .yuv (para testar sem o arquivo.dat de 7 GB).
 * Uso: gerar_teste entrada.yuv saida.dat saida_raiz.dat
 * Divide o arquivo em pedacos de 1024 bytes, chaves 0,1,2,... (igual ao enunciado). */
#include "bmais.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 4) { fprintf(stderr, "Uso: %s entrada.yuv saida.dat raiz.dat\n", argv[0]); return 1; }
    FILE *in = fopen(argv[1], "rb");
    if (!in) { perror("entrada"); return 1; }
    BMais t;
    if (!bmais_abrir(&t, argv[2], argv[3])) { fprintf(stderr, "falha ao abrir arvore\n"); return 1; }
    bmais_limpar(&t);
    static tItem it;
    int chave = 0;
    size_t n;
    while ((n = fread(it.dados, 1, sizeof it.dados, in)) > 0) {
        it.chave = chave++;
        it.tamanhoDados = (int)n;
        if (!bmais_inserir(&t, it)) { fprintf(stderr, "falha ao inserir %d\n", it.chave); return 1; }
    }
    printf("%d chaves inseridas\n", chave);
    bmais_fechar(&t);
    fclose(in);
    return 0;
}
