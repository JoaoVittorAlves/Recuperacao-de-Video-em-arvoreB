/* Recuperacao do arquivo (6,0 pontos).
 * Percorre as chaves 0,1,2,... com bmais_buscar e grava os bytes no arquivo de saida.
 * Uso: recuperar arquivo.dat raizABM.dat saida.yuv */
#include "bmais.h"
#include <stdio.h>
#include <stdint.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Uso: %s <arvore.dat> <raiz.dat> <saida.yuv>\n", argv[0]);
        return 1;
    }
    BMais arvore;
    if (!bmais_abrir_leitura(&arvore, argv[1], argv[2])) {   /* "rb": nunca altera o arquivo */
        fprintf(stderr, "Nao foi possivel abrir a arvore (%s / %s).\n", argv[1], argv[2]);
        return 1;
    }
    FILE *out = fopen(argv[3], "wb");
    if (!out) { perror("saida"); bmais_fechar(&arvore); return 1; }

    static tItem item;               /* static: tItem tem ~1 KB */
    uint64_t total = 0;
    int chave = 0;
    while (bmais_buscar(&arvore, chave, &item)) {
        if (fwrite(item.dados, 1, (size_t)item.tamanhoDados, out) != (size_t)item.tamanhoDados) {
            perror("escrita"); break;
        }
        total += (uint64_t)item.tamanhoDados;
        if (++chave % 100000 == 0)
            fprintf(stderr, "\r%d chaves, %.2f GB", chave, total / 1e9);
    }
    fprintf(stderr, "\n");
    printf("Chaves recuperadas: %d (0..%d)\nBytes gravados: %llu\n",
           chave, chave - 1, (unsigned long long)total);
    const uint64_t frame = 3840ull * 2160 * 3 / 2;
    printf("Frames 4K yuv420p: %llu (resto %llu bytes)\n",
           (unsigned long long)(total / frame), (unsigned long long)(total % frame));

    fclose(out);
    bmais_fechar(&arvore);
    return 0;
}
