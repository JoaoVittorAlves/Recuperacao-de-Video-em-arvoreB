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
Este trabalho recupera e reproduz um vídeo yuv420p 3840x2160 armazenado em uma árvore B+ em disco (chaves 0, 1, 2, ... com pedaços de 1 KB). O programa `recuperar` percorre as chaves em ordem com `bmais_buscar` e regrava o arquivo original. O player `player_bmais`, em C com SDL2, calcula a chave inicial de cada frame (frame N começa no byte N x 12.441.600, ou seja, na chave N x 12.150), lê os bytes pela função de busca da árvore B+ e envia os planos Y, U e V a uma textura IYUV, sem leitura do arquivo recuperado. Para tornar a busca de chaves consecutivas viável, `bmais_buscar` mantém em cache a última folha lida e segue o ponteiro `proxima` das folhas, de modo que cada folha vai ao disco uma só vez por frame.

Como funcionalidades extras, o player oferece reprodução reversa, avanço e retrocesso quadro a quadro, mudança da taxa de quadros, loop, salto para início e fim, e filtros aplicados diretamente nos planos YUV (tons de cinza, negativo, espelhamento e brilho). Uma tabela de dispersão com encadeamento e política LRU guarda os últimos 12 frames lidos, indexados pelo número do frame, o que torna retroceder e repetir trechos quase instantâneo. A abertura da árvore em modo somente leitura e o posicionamento de 64 bits (arquivo de mais de 2 GB) foram adicionados à implementação original.
