# Tutorial de testes: recuperação e player do vídeo em árvore B+

Este guia mostra, passo a passo, como compilar e testar o projeto no seu computador, do zero. Ele cobre:

- **Recuperação** (parte de 6,0): o programa `recuperar` lê as chaves 0, 1, 2… da árvore e recria o vídeo.
- **Player** (partes de 8,0 e 10,0): o programa `player_bmais` toca o vídeo lendo os bytes direto da árvore B+ com `bmais_buscar`, com funções extras e uma tabela de dispersão como cache.

O passo a passo é para **Windows**. Quem usa macOS ou Linux deve ver as observações no fim de cada passo.

Tempo estimado: uns 40 minutos, quase todo gasto na instalação e na cópia dos arquivos grandes.

---

## Passo 0: O que você precisa ter

| Item | Detalhe |
|---|---|
| `arquivo.dat` | A árvore B+ do professor: **7.582.662.384 bytes** (~7,6 GB) |
| `raizABM.dat` | Arquivo da raiz: **4 bytes** |
| `yuv420p_player_sdl.c` | Player do professor, para conferir o vídeo recuperado |
| Espaço livre | **~12 GB**: 7,6 GB da árvore + 3,7 GB do vídeo recuperado |
| Disco | De preferência **SSD**. Em HD comum, ou dentro do OneDrive ou Google Drive, o player fica muito lento (~2 s por frame) |

Confira o tamanho do `arquivo.dat` (botão direito → Propriedades → "Tamanho"). Tem que ser exatamente 7.582.662.384 bytes. Se for diferente, o download veio incompleto.

---

## Passo 1: Instalar o compilador e o SDL2

### Windows (MSYS2)

1. Baixe e instale o MSYS2 em **https://www.msys2.org**, com as opções padrão. Ele vai para `C:\msys64`.
2. No menu Iniciar, abra o terminal **"MSYS2 UCRT64"**.
   - ⚠️ Tem que ser o **UCRT64**, que tem ícone amarelo/dourado. Os terminais "MSYS2 MSYS" e "MINGW64" não servem.
3. Atualize o sistema:
   ```
   pacman -Syu
   ```
   Confirme com `S` ou `Y`. Se o terminal fechar sozinho, abra o "MSYS2 UCRT64" de novo e rode `pacman -Syu` mais uma vez.
4. Instale o gcc, o SDL2, o make e o git:
   ```
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 make git
   ```
5. Confira se deu certo:
   ```
   gcc --version
   sdl2-config --version
   ```
   Os dois comandos devem mostrar uma versão (por exemplo, `gcc ... 16.2.0` e `2.32.10`), não "command not found".

> **Dicas do terminal MSYS2:** colar é **Shift+Insert** (Ctrl+V não funciona). Use **Tab** para completar nomes de pastas e arquivos.

### macOS
```
xcode-select --install
brew install sdl2
```

### Linux (Ubuntu/Debian)
```
sudo apt install build-essential libsdl2-dev git
```

---

## Passo 2: Copiar os arquivos de dados para o SSD

Crie a pasta **`C:\videoB`** e copie para ela:
- `arquivo.dat`
- `raizABM.dat`
- `yuv420p_player_sdl.c`

Isso pode ser feito pelo Explorador de Arquivos, normalmente. A cópia de 7,6 GB leva alguns minutos.

⚠️ **Não coloque os `.dat` dentro da pasta do projeto nem em pastas do OneDrive ou Google Drive.** Eles são grandes demais para o git, o serviço de nuvem tenta sincronizar tudo, e o player fica lento.

Todos os comandos deste tutorial usam o caminho `C:/videoB/`, com barra normal. Se você usar outra pasta, troque o caminho em todos eles.

> **macOS/Linux:** use, por exemplo, `~/videoB`, e troque `C:/videoB/` por `~/videoB/` nos comandos.

---

## Passo 3: Baixar o código atualizado da `main`

As correções que vamos testar (compilação no Windows, player a 30 fps, correção do loop) entraram na `main` com o merge da **PR #1**.

No terminal **MSYS2 UCRT64**:

**Se você ainda não tem o repositório no computador:**
```
mkdir -p /c/projetos
cd /c/projetos
git clone https://github.com/JoaoVittorAlves/Recuperacao-de-Video-em-arvoreB.git
cd Recuperacao-de-Video-em-arvoreB
```

**Se você já tem o repositório:**
```
cd /c/caminho/da/sua/pasta/Recuperacao-de-Video-em-arvoreB
git checkout main
git pull
```

Confira se você tem a versão certa:
```
git log --oneline -4
```
Devem aparecer estes commits:
```
46bceda Merge pull request #1 from JoaoVittorAlves/ajustes-windows
4012283 Player: voltar a tocar depois do fim com loop desligado
8809a91 Compilacao no Windows (MSYS2) e ajustes no player
41c94a0 iniciando projeto
```
O `46bceda` pode estar acompanhado de commits mais novos. Se não aparecer, rode `git pull` de novo.

> No MSYS2, os discos do Windows ficam em `/c`, `/d` etc. Exemplo: `C:\projetos` vira `/c/projetos`. Se o caminho tiver espaços, coloque entre aspas: `cd "/c/Meus Projetos/..."`.

---

## Passo 4: Compilar

Na pasta do projeto, rode:
```
make
```

**Resultado esperado:** três linhas `gcc ...`, **sem nenhum aviso (warning) e sem erro**.
```
gcc -Wall -Wextra -std=c11 -O2 recuperar.c bmais.c pilha.c -o recuperar
gcc -Wall -Wextra -std=c11 -O2 player_bmais.c bmais.c pilha.c ... -lSDL2 -o player_bmais
gcc -Wall -Wextra -std=c11 -O2 gerar_teste.c bmais.c pilha.c -o gerar_teste
```

Confira se os executáveis foram criados:
```
ls *.exe
```
Deve mostrar `gerar_teste.exe`, `player_bmais.exe` e `recuperar.exe`. No macOS e no Linux, rode `ls` e procure os mesmos nomes, sem `.exe`.

- [ ] **Teste 1 ok:** compilou sem avisos.

---

## Passo 5: Testar a recuperação (parte de 6,0)

```
./recuperar C:/videoB/arquivo.dat C:/videoB/raizABM.dat C:/videoB/saida.yuv
```

O programa mostra o progresso (`100000 chaves, 0.10 GB`…) e leva alguns minutos. No final, **tem que aparecer exatamente:**
```
Chaves recuperadas: 3645000 (0..3644999)
Bytes gravados: 3732480000
Frames 4K yuv420p: 300 (resto 0 bytes)
```

O que cada linha confirma:
- **3.645.000 chaves**, de 0 a 3.644.999, sem nenhuma faltando.
- **3.732.480.000 bytes** = 300 frames × 12.441.600 bytes por frame (3840 × 2160 × 1,5).
- **Resto 0** significa que o arquivo tem um número inteiro de frames, sem bytes sobrando.

- [ ] **Teste 2 ok:** os números batem.

> ℹ️ **Não compare com o `Bund Nightscape.yuv`.** Ele tem o mesmo tamanho, mas é **outro vídeo**: é o exemplo que veio com o player do professor. Já conferimos: ele é uma cena noturna, bem mais escura que o vídeo da árvore. O `cmp` vai dizer que são diferentes, e isso não é erro.

---

## Passo 6: Ver o vídeo recuperado no player do professor

Compile o player do professor:
```
gcc C:/videoB/yuv420p_player_sdl.c $(sdl2-config --cflags --libs) -o player_prof
```
E rode com o vídeo recuperado:
```
./player_prof C:/videoB/saida.yuv 3840 2160 30
```

**Resultado esperado:** a janela abre e o vídeo toca com imagem nítida e cores normais. Não pode aparecer tela verde ou rosa, listras diagonais nem imagem deslocada. Espaço pausa, e Q ou Esc fecha.

A janela abre em tamanho 4K e pode ficar maior que a tela. Se ficar, arraste a borda para diminuir.

Grave na memória como a imagem está. No próximo passo, o `player_bmais` tem que mostrar exatamente a mesma imagem.

- [ ] **Teste 3 ok:** o vídeo recuperado toca corretamente.

---

## Passo 7: Testar o player que lê direto da árvore (partes de 8,0 e 10,0)

```
./player_bmais C:/videoB/arquivo.dat C:/videoB/raizABM.dat 3840 2160 30
```

**Resultado esperado:**
- Abre uma janela "Player B+" com **o mesmo vídeo do Passo 6**.
- O vídeo toca normalmente e, ao chegar no fim, volta para o início.
- O **título da janela** mostra o estado do player, assim:
  ```
  Frame 136/300 | 30.0 fps > | loop | br+0 | cache 0/135 | 20 ms/frame
  ```

| Parte do título | O que significa |
|---|---|
| `Frame 136/300` | Frame atual e total de frames |
| `30.0 fps` | Taxa de quadros atual |
| `>` ou `< (reverso)` | Direção da reprodução |
| `[pausa]` / `[fim - ESPACO recomeca]` | Estado da reprodução |
| `loop` / `sem loop` | Se o vídeo volta ao início ao terminar |
| `cinza neg espelho br+20` | Filtros ligados e nível de brilho |
| `cache 5/140` | Acertos / total de buscas na tabela de dispersão |
| `20 ms/frame` | Tempo para ler e mostrar um frame. **Precisa ficar abaixo de ~33 ms para dar 30 fps** |

- [ ] **Teste 4 ok:** o vídeo toca, é igual ao do player do professor e fica em torno de 30 fps (ms/frame abaixo de 33).

Anote o valor de **ms/frame** que aparece no seu computador.

---

## Passo 8: Testar cada tecla

⚠️ **Clique na janela do vídeo antes de apertar as teclas**, senão elas vão para o terminal.

Teste uma tecla por vez e marque:

| ✓ | Tecla | Como testar | Resultado esperado |
|---|---|---|---|
| [ ] | **Espaço** | Apertar 2 vezes | Pausa (`[pausa]` no título) e depois continua |
| [ ] | **→** | Apertar algumas vezes | Pausa e avança **1 frame por vez** |
| [ ] | **←** | Apertar algumas vezes | Pausa e volta **1 frame por vez** |
| [ ] | **R** | Apertar com o vídeo tocando | Toca de trás para frente: `< (reverso)` no título. Apertar de novo volta ao normal |
| [ ] | **↑** | Apertar 1 vez | O fps vai para 60 e o vídeo fica mais rápido |
| [ ] | **↓** | Apertar 2 vezes | O fps vai para 15 e o vídeo fica em câmera lenta |
| [ ] | **0** (zero) | Apertar | O fps volta para 30 |
| [ ] | **Home** | Apertar | Vai para o frame 1 |
| [ ] | **End** | Apertar | Vai para o frame 300 |
| [ ] | **G** | Apertar | Imagem em tons de cinza (`cinza` no título) |
| [ ] | **N** | Apertar | Negativo: o claro vira escuro (`neg`) |
| [ ] | **M** | Apertar | Imagem espelhada na horizontal (`espelho`) |
| [ ] | **]** | Apertar 2 vezes | Imagem mais clara (`br+40`) |
| [ ] | **[** | Apertar 4 vezes | Imagem mais escura (`br-40`) |
| [ ] | **C** | Apertar com filtros ligados | Remove todos os filtros e o brilho |
| [ ] | **Q** ou **Esc** | Apertar | Fecha o player |

Se as teclas `[` e `]` não fizerem nada (pode acontecer em alguns teclados ABNT2), anote isso no resultado.

---

## Passo 9: Testar o cache (tabela de dispersão)

O player guarda os **últimos 12 frames** numa tabela de dispersão com política LRU. Voltar para um frame recente não precisa ler a árvore de novo.

1. Abra o player e deixe o vídeo tocar alguns segundos.
2. Aperte **Espaço** para pausar.
3. Aperte **←** umas 10 vezes, devagar.
4. Observe no título:
   - o **primeiro número** de `cache X/Y` sobe a cada ←, porque é um acerto no cache;
   - o **ms/frame** cai bastante, porque o frame já estava na memória.
5. Agora aperte **←** mais umas 10 vezes. Depois do 12º frame para trás, o primeiro número **para de subir**, porque esses frames já saíram do cache e precisam ser lidos da árvore de novo.

- [ ] **Teste 5 ok:** o contador de acertos sobe ao voltar frames recentes.

---

## Passo 10: Testar o loop (tecla L), que foi corrigido na PR #1

Antes da correção, depois de desligar o loop, o vídeo parava no fim e **não voltava mais a tocar**. Teste nesta ordem:

| ✓ | Ação | Resultado esperado no título |
|---|---|---|
| [ ] | Aperte **L** | Muda de `loop` para `sem loop` |
| [ ] | Aperte **End** e espere 1 segundo | `Frame 300/300` e `[fim - ESPACO recomeca]` |
| [ ] | Aperte **Espaço** | O vídeo **recomeça do início** e continua `sem loop` |
| [ ] | Aperte **End** de novo | Para no fim outra vez, com `[fim - ESPACO recomeca]` |
| [ ] | Aperte **L** | Muda para `loop` e o vídeo **continua tocando sozinho** a partir do início |

- [ ] **Teste 6 ok:** o vídeo nunca fica travado no fim.

---

## Passo 11: Testar a mensagem de erro

Rode com um caminho que não existe:
```
./player_bmais C:/videoB/naoexiste.dat C:/videoB/raizABM.dat 3840 2160 30
```

**Resultado esperado:** abre uma **caixa de diálogo de erro** "Player B+" dizendo que não foi possível abrir a árvore. Antes da correção, o programa fechava sem mostrar nada.

- [ ] **Teste 7 ok:** a caixa de erro aparece.

---

## Problemas comuns

| Problema | Causa e solução |
|---|---|
| `sdl2-config: command not found` ou `gcc: command not found` | Você está no terminal errado. Abra o **"MSYS2 UCRT64"**, não o "MSYS2 MSYS", o PowerShell ou o CMD. Se mesmo assim não funcionar, repita o Passo 1. |
| `make: cc: No such file or directory` / `CreateProcess(NULL, cc ...)` | O seu código é anterior ao merge da PR #1. Rode `git checkout main` e `git pull` (Passo 3). |
| `make: *** No targets specified and no makefile found` | Você não está na pasta do projeto. Use `cd` até a pasta onde está o `Makefile` e confira com `ls`. |
| Ao abrir o `.exe` com dois cliques: "SDL2.dll não foi encontrado" | Rode pelo terminal MSYS2 UCRT64, ou copie `C:\msys64\ucrt64\bin\SDL2.dll` para a pasta do projeto. |
| Caixa de erro "Nao foi possivel abrir a arvore" | O caminho do `arquivo.dat` ou do `raizABM.dat` está errado. Confira com `ls -l C:/videoB/`. |
| Player muito lento (centenas ou milhares de ms/frame) | Os `.dat` estão num HD comum ou numa pasta do OneDrive ou Google Drive. Copie para um SSD (Passo 2). Na primeira vez que o vídeo toca, ele pode ser um pouco mais lento: deixe dar uma volta completa e veja de novo. |
| As teclas não fazem nada | Clique na janela do vídeo para ela ficar em foco. |
| `Frames 4K yuv420p: ... (resto X bytes)` com X diferente de 0 | O `arquivo.dat` está incompleto ou corrompido. Confira o tamanho (Passo 0) e copie de novo. |
| `cmp: command not found` | Não é necessário para este tutorial. Se quiser o comando: `pacman -S diffutils`. |

---
