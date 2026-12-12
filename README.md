# Vídeo 4K em árvore B+ — recuperação e player

## Arquivos
| Arquivo | Função |
|---|---|
| `bmais.c/.h`, `pilha.c/.h` | Árvore B+ do professor (sem alterações) |
| `bmais_cache.c/.h` | Busca na árvore com cache (nós internos em tabela de dispersão + folhas em LRU) |
| `tabela.c/.h` | Tabela de dispersão (encadeamento) |
| `raiz_util.c/.h`, `achar_raiz.c` | Descobre a raiz quando não há `raiz.dat` |
| `recuperar.c` | Recria o arquivo de vídeo a partir das chaves 0, 1, 2… (6,0 pts) |
| `video_btree.c/.h` | Quadros da árvore: thread carregadora + cache de quadros (tabela de dispersão) |
| `player.c` | Player SDL2 lendo da árvore, com extras (8,0 e 10,0 pts) |
| `gerar_teste.c`, `teste_video.c`, `teste.sh` | Testes com um vídeo sintético pequeno (`make teste`) |

## Compilar
- macOS: `brew install sdl2` · Ubuntu/Debian: `sudo apt install build-essential libsdl2-dev`
- Windows: use WSL (mais simples) ou MSYS2/MinGW-w64 com SDL2 e pthreads.
- `make` gera `recuperar`, `achar_raiz` e `player`.

## Usar
```
./achar_raiz arquivo.dat raiz.dat          # opcional: descobre e grava a raiz
./recuperar arquivo.dat video.yuv          # tier 1: recria o arquivo (usa raiz.dat se passar --raiz)
./recuperar arquivo.dat video.yuv --original --max 2000   # usa o bmais_buscar do professor (lento)
./player arquivo.dat                       # 3840x2160, 30 fps
./player arquivo.dat --raiz raiz.dat --cache 16 --loop
```
Conferir o resultado: `ffplay -f rawvideo -pixel_format yuv420p -video_size 3840x2160 -framerate 30 video.yuv`

## Observações
- Se a leitura de um quadro demora mais que 33 ms (ver "ms/quadro" no título), a reprodução fica abaixo de 30 fps; o player espera o quadro em vez de pular. Aumentar `--cache`, usar SSD e rodar uma segunda vez (cache do SO) ajudam.
- `--cache N` usa cerca de (N+2) × 12 MB de memória em 4K.
- A raiz só é procurada quando `--raiz` não é informado; a varredura lê apenas cabeçalhos dos nós.

## Como executar no Windows

### Requisitos
- Windows 10 ou 11 (64 bits).
- O arquivo da árvore B+ (`arquivo.dat`) com o vídeo 4K (3840×2160, yuv420p, 30 fps).
- Para reproduzir o vídeo: as DLLs `SDL2.dll` e `libwinpthread-1.dll` na mesma pasta do `player.exe` (veja a Opção B, passo 3).
- Opcional, para conferir o resultado: [FFmpeg](https://ffmpeg.org/download.html) (`ffplay`).

### Sequencia de instrucoes no terminal MSYS2 UCTR64
- Compilar
mingw32-make 
- Copiar as DLLs 
cp /ucrt64/bin/SDL2.dll /ucrt64/bin/libwinpthread-1.dll .
- Conferir o arquivo de dados
ls -lh *.dat
- Descobrir a raiz da arvore
./achar_raiz arquivo.dat raiz.dat
- Recuperar o video
./recuperar arquivo.dat video.yuv --raiz raiz.dat
- Reproduzir direto da arvore
./player arquivo.dat --raiz raiz.dat 

- Reproduzir mudando cache e fps
./player SEU_ARQUIVO.dat --raiz raiz.dat --fps 24 --cache 16 

### Teclas do player
| Tecla | Ação |
|---|---|
| Espaço | Pausa |
| ← / → | Quadro a quadro |
| ↑ / ↓ | Velocidade (0,125× a 8×) |
| R | Inverte o sentido |
| L | Liga/desliga o loop |
| PgUp / PgDn | ±1 segundo |
| Home / End | Início / fim |
| 0–6 | Filtros (nenhum, cinza, negativo, sépia, bordas, espelho H, espelho V) |
| S | Salva o quadro atual em PPM |
| F | Tela cheia |
| Q / Esc | Sai |

### Problemas comuns
- **"SDL2.dll não foi encontrado"**: copie `SDL2.dll` e `libwinpthread-1.dll` para a pasta do `player.exe` (Opção B, passo 5).
- **"gcc/mingw32-make não encontrado"**: abra o terminal **MSYS2 UCRT64**, e não o Prompt de Comando comum.
- **Reprodução abaixo de 30 fps**: aumente `--cache` (cada unidade usa cerca de 12 MB de RAM em 4K), use um SSD e execute uma segunda vez, pois o cache do Windows acelera a leitura.
- **Pouco espaço em disco**: o `video.yuv` recuperado é bruto e ocupa vários GB.