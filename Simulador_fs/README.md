# Simulador Comparativo de Sistemas de Arquivos: FAT, EXT e NTFS

Projeto desenvolvido para a disciplina de **Sistemas Operacionais** (IFCE — Campus Maracanaú) com o objetivo de comparar experimentalmente fragmentação interna, fragmentação externa, custo de acesso e overhead de metadados entre **FAT**, **EXT (com I-nodes e grupos de blocos)** e **NTFS (com MFT e runs)**.

## Estrutura do Repositório
- `src/simulador.h` e `src/disco.c`: Abstração do disco virtual (vetor de clusters e bitmap de blocos livres).
- `src/fat.h` e `src/fat.c`: Alocador FAT (*first-fit* encadeado).
- `src/ext.h` e `src/ext.c`: Alocador EXT com tabela de i-nodes (12 diretos + indireto simples, duplo e triplo) e alocação contígua preferencial por grupo de blocos.
- `src/ntfs.h` e `src/ntfs.c`: Alocador NTFS com MFT reservada (12,5%), arquivos residentes ($\le 700\text{ B}$) e *best-fit* por *runs*.
- `src/main.c`: Gerador determinístico de carga (10 sementes) e exportador de métricas para CSV.
- `gerador_graficos.py`: Script Python (`pandas` + `matplotlib`) para geração dos gráficos do relatório.

## Como Compilar e Executar
```bash
gcc -O2 -Wall -Wextra -std=c99 -Isrc src/disco.c src/fat.c src/ext.c src/ntfs.c src/main.c -o simulador -lm
./simulador
python gerador_graficos.py
