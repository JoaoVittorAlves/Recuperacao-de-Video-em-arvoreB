# Recuperação de vídeo 4K yuv420p em árvore B+

## Compilar
macOS: `brew install sdl2` · Ubuntu/Debian: `sudo apt install libsdl2-dev` · depois `make`

Windows (MSYS2):
1. Instale o MSYS2 (https://www.msys2.org ou `winget install MSYS2.MSYS2 --source winget`).
2. Abra o terminal **MSYS2 UCRT64** e instale gcc 64 bits, SDL2 e make:
   ```
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 make
   ```
3. Na pasta do projeto (ex.: `cd "/d/OneDrive/Documentos/.../Recuperacao-de-Video-em-arvoreB"`), rode `make`.
4. Para rodar o player fora do terminal MSYS2, copie `C:\msys64\ucrt64\bin\SDL2.dll` para a pasta do executável.

Sem SDL, `make recuperar` também compila com o MinGW antigo de 32 bits (o `bmais.c` usa `fseeko64`/`ftello64` para passar de 2 GB).

## Usar (com os arquivos do enunciado)
```
# 6,0 pts: recria o vídeo (precisa de ~3,5 GB livres)
./recuperar arquivo.dat raizABM.dat saida.yuv

# 8,0 e 10,0 pts: player lendo direto da árvore
./player_bmais arquivo.dat raizABM.dat 3840 2160 30
```
Teclas: ESPAÇO pausa · ←/→ frame a frame · R reverso · ↑/↓ dobra/divide o fps · 0 fps original ·
HOME/END início/fim · L loop · G cinza · N negativo · M espelho · [ ] brilho · C limpa filtros · Q/ESC sai.

Teste sem o arquivo de 7 GB: `./gerar_teste video.yuv arvore.dat raiz.dat` cria uma árvore a partir de qualquer .yuv.

## Texto para a entrega
Este trabalho recupera e reproduz um vídeo yuv420p de 3840x2160, com 300 frames a 30 quadros por segundo, armazenado em uma árvore B+ em disco. As chaves 0, 1, 2, ... guardam pedaços de 1 KB do arquivo de vídeo. A árvore é formada por nós de tamanho fixo (tNo): os nós internos guardam chaves separadoras e ponteiros para os filhos, e as folhas guardam os itens (tItem) e se ligam à folha seguinte pelo campo proxima. Uma pilha de passos guarda o caminho da raiz até a folha durante a inserção e a remoção. O programa "recuperar" percorre as chaves em ordem, a partir da 0, com a função de busca da árvore (bmais_buscar) e recria o arquivo original, com 3.645.000 chaves e 300 frames exatos. O player "player_bmais", escrito em C com a biblioteca SDL2 e desenvolvido com auxílio de LLM, calcula a chave inicial de cada frame (o frame N começa na chave N x 12.150), lê os bytes exclusivamente pela função de busca da árvore e envia os planos Y, U e V a uma textura IYUV, sem converter para RGB. Como cada frame exige 12.150 buscas, a função bmais_buscar mantém em cache a última folha lida e segue o ponteiro proxima, de modo que cada folha vai ao disco uma única vez. O total de frames é descoberto por uma busca exponencial seguida de uma busca binária, sem percorrer todas as chaves.

Como funcionalidades extras, o player oferece reprodução reversa, avanço e retrocesso quadro a quadro, mudança da taxa de quadros, loop e salto para o início e o fim do vídeo. Também aplica filtros diretamente nos planos YUV: tons de cinza, negativo, espelhamento e brilho. Uma tabela de dispersão com encadeamento e política LRU guarda os 12 últimos frames lidos, indexados pelo número do frame, o que torna quase instantâneo retroceder e repetir trechos. A árvore é aberta em modo somente leitura, para nunca alterar o arquivo original, e o posicionamento no arquivo usa 64 bits, porque o arquivo da árvore passa de 7 GB.