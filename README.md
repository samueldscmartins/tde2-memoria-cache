# Simulação de Memória Cache ;; TDE 2 (FBI4019)

Código-fonte utilizado nos experimentos do TDE 2 da disciplina **FBI4019 - Fundamentos de Arquitetura de Computadores** (UCS).

## Arquivos

- `simula_cache.c`: simulador parametrizável de memória cache disponibilizado no AVA.
- `experimentos.c`: executor em C que automatiza os cinco conjuntos de experimentos descritos no roteiro e calcula as médias de largura de banda.
- `Makefile`: regras de compilação e execução.

## Compilação

```sh
gcc -O2 -Wall -Wextra -o simula_cache simula_cache.c
gcc -O2 -Wall -Wextra -o experimentos experimentos.c
```

Ou via `make`:

```sh
make
```

## Execução

Execução individual do simulador:

```sh
./simula_cache <arquivo_trace> <politica_escrita> <tam_bloco> <num_blocos> <assoc> <hit_time> <substituicao> <tempo_mem>
```

Exemplo (write-through, bloco de 128 B, 64 blocos, 4 vias, hit time 4 ns, LRU, memória 60 ns):

```sh
./simula_cache arquivo_oficial.txt 0 128 64 4 4 LRU 60
```

Execução automatizada de todos os experimentos:

```sh
./experimentos arquivo_oficial.txt
```
