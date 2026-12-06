# Previsão de retornos de alta frequência com k-NN paralelo

Projeto prático da disciplina GAC105 – Programação Paralela e Concorrente (UFLA).
**Arthur Soares Marques, Lana da Silva Miranda e Marcos Vinícius Pereira.**

O tema 9 propõe processar dados históricos de mercado em um cenário para o Nubank.
Este protótipo usa fechamentos reais de BTC/USDT a cada segundo para estimar o
próximo retorno. Cada consulta encontra as oito janelas mais próximas de um
vetor de 16 retornos e calcula a média de seus alvos. A versão OpenMP divide as
consultas independentes entre threads. Ambas usam o mesmo núcleo de busca.

## Reprodução

Requisitos: Linux, GNU Make, g++ com OpenMP, `lscpu` e Python 3. O benchmark completo
usa até oito threads. Para gerar as figuras, instale o Matplotlib em um ambiente
Python, por exemplo com `python3 -m pip install matplotlib`.

```sh
make
make benchmark
python3 scripts/analisar.py
```

A entrega inclui o CSV com os fechamentos utilizados. Para recriá-lo,
`make dados` baixa o arquivo público original e verifica seu SHA-256. Consulte
[dados/README.md](dados/README.md) para preparar a série a partir de um ZIP local.
Se quiser preservar os resultados publicados, execute a nova rodada em outra pasta.

```sh
python3 scripts/benchmark.py --saida resultados-novos
python3 scripts/analisar.py --resultados resultados-novos
```

Para uma máquina menor, passe `--max-threads 2` ou `--max-threads 4` ao benchmark.
Use `--sem-grafico` no script de análise para gerar somente as tabelas sem Matplotlib.

## Demonstração rápida

```sh
make
OMP_PLACES=cores OMP_PROC_BIND=close ./build/knn dados/btcusdt_1s.csv 4096 256 /tmp/previsoes-ppc.csv 4
```

A saída padrão é o CSV de tempos. O programa registra 10 tempos por configuração e
encerra com erro se alguma previsão paralela divergir do vetor sequencial. O último
argumento é o número máximo de threads. A demonstração usa 256 consultas, enquanto
o experimento do artigo usa 4.096.

## Arquivos da entrega

- `src/knn.cpp` contém o algoritmo, a versão sequencial, o laço OpenMP e o cronômetro.
- `scripts/` prepara os dados, executa as rodadas e consolida as medições.
- `resultados/` contém ambiente, 150 tempos brutos, previsões, métricas e gráficos.
- `artigo/Relatorio_PPC.pdf` é o artigo preparado no modelo oficial da SBC. O ODT é editável.
- `forum.md` e `apresentacao.md` contêm o texto da inscrição e o roteiro da defesa.

Com 65.536 janelas, o tempo médio caiu de 1,258 s na execução sequencial para
0,177 s com oito threads (7,09× e 88,7% de eficiência). A persistência do preço
teve MAE e RMSE menores que o k-NN nos três históricos. Esses valores correspondem
ao ambiente registrado e ao recorte de um dia descrito no artigo.
