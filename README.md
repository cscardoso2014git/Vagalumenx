# Vagalume — port para Nintendo Switch (homebrew / Atmosphere)

Port do seu `Vagalume.html` para um `.nro` que roda pelo Homebrew Menu.

## Controles
| Ação | Controle |
|---|---|
| Mover a foto | Analógico esquerdo, direcional ←/→, ou arrastar o dedo na tela (portátil) |
| Jogar / jogar de novo | A, ou tocar na tela |
| Sair | + |

O recorde é salvo em `sdmc:/switch/Vagalume/best.txt`.

## Como compilar

### Opção 1 — Docker (mais fácil)
```sh
./build-docker.sh
```
### Opção 2 — devkitPro instalado
```sh
sudo dkp-pacman -S switch-dev switch-sdl2 switch-sdl2_ttf switch-pkg-config
make
```
### Opção 3 — GitHub (sem instalar nada)
1. Crie um repositório no github.com e envie **todos** os arquivos desta pasta (inclusive a pasta oculta `.github`).
2. Abra a aba **Actions** e aguarde o job "Compilar Vagalume.nro" ficar verde (1–3 min).
3. Clique no job e baixe o arquivo **Vagalume-nro** em *Artifacts* (vem num .zip com o `Vagalume.nro`).

As opções geram `Vagalume.nro` (os assets ficam embutidos via romfs).

## Como instalar
Copie o `Vagalume.nro` para o cartão SD em `/switch/Vagalume/Vagalume.nro`,
abra o **Homebrew Menu** (segure R ao abrir um jogo, ou use o álbum) e escolha *Vagalume*.

## O que tem aqui
- `source/game.c|h` — lógica do jogo em C puro (port 1:1 do JS), testada via `tests/sim_test.c`.
- `source/main.c` — vídeo/entrada/texto (SDL2 + libnx).
- `romfs/` — imagens geradas por `tools/make_assets.py` a partir do seu HTML
  (rode `python3 tools/make_assets.py` se quiser trocar as fotos; precisa de Pillow e numpy).
- `tools/Vagalume.html` — seu jogo original.

## Ajustes de dificuldade
No topo de `source/game.h`: `SPAWN_BASE`, `SPAWN_MIN`, `SPAWN_DIV`, `LIVES_START`.
A tela do Switch é bem mais larga que um celular, então o intervalo de queda foi
reduzido em relação ao original; se achar fácil/difícil demais, é só mexer ali.

## Rodar no PC (opcional, para testar)
`gcc source/*.c -Isource $(sdl2-config --cflags --libs) -lSDL2_ttf -lm -o vagalume`
e aponte `VAGALUME_FONT=/caminho/qualquer.ttf` (no Switch a fonte vem do próprio sistema).
Setas = mover, Enter = jogar, Esc = sair.
