# Roteiro da apresentação

Divisão sugerida para aproximadamente 8 minutos. Cada integrante deve saber
explicar a previsão, a divisão do laço e a comparação de desempenho.

## Arthur · cenário, dados e algoritmo (2 a 3 min)

- Apresente o tema 9 e explique o custo de procurar padrões em séries com muitas
  observações. Os dados públicos são de BTC/USDT à vista, com 86.400 candles de
  um segundo de 1º de junho de 2024.
- Mostre o que entra e o que sai. Para prever o próximo retorno, pegue os 16
  retornos anteriores, encontre oito janelas históricas semelhantes e faça a
  média de seus alvos. Exemplo didático com k = 3: alvos de +2, −1 e +2 pontos-base
  produzem previsão de +1 ponto-base.
- Explique a ordem temporal. Os vizinhos vêm de antes do primeiro retorno usado
  pelas consultas. As previsões usam só os retornos observados até aquele instante.
  A referência de preço constante sempre prevê retorno zero.

## Lana · paralelização e metodologia (2 a 3 min)

- Abra `src/knn.cpp`. Mostre `predict`, `sequential` e `parallel`. A busca
  percorre todas as janelas e mantém os oito melhores vizinhos em um heap máximo.
- Mostre o `omp for schedule(static)`. Cada thread recebe um bloco de consultas,
  lê dados compartilhados e grava em posições próprias do vetor. O heap é local.
  A barreira deixa os resultados prontos para a comparação.
- Apresente o Ryzen 7 8700G (8 núcleos físicos), a versão sequencial de referência,
  1/2/4/8 threads, três tamanhos de histórico, 4.096 consultas por configuração
  e 10 medições por configuração. O cronômetro mede a inferência em lote.
- Se houver tempo, rode a demonstração rápida indicada no README. O CSV da demo
  terá 256 consultas. Use os CSVs e gráficos arquivados para apresentar as
  medições oficiais do projeto.

## Marcos · resultados e discussão (2 a 3 min)

- Mostre a Figura 1. No maior histórico, a média caiu de 1,258 s para 0,177 s
  com oito threads, speedup de 7,09× e eficiência de 88,7%.
- Explique os cálculos. Speedup é tempo sequencial dividido pelo paralelo.
  Eficiência divide o speedup pelo número de threads. Karp–Flatt resume efeitos
  que afastam a medição da escala ideal. Para oito threads, caiu de 9,06% no
  menor histórico para 1,83% no maior.
- Mostre a Tabela 2. A persistência teve MAE e RMSE menores em todos os tamanhos.
  A contribuição medida foi acelerar a busca, e o erro foi avaliado em um dia,
  para um único ativo e horizonte.
- Declare o uso de IA. O OpenAI Codex auxiliou na implementação sequencial e
  paralela, nos scripts e no relatório. Os tempos e previsões vieram das
  execuções registradas em CSV.

## Perguntas para ensaiar em grupo

1. **Por que paralelizar por consulta?** As consultas usam o mesmo histórico e
   podem ser calculadas de maneira independente. Cada thread atualiza saídas
   próprias e não precisa combinar heaps parciais.
2. **O que muda com o tamanho do histórico?** Cada consulta compara mais
   candidatos. O tempo cresce, e o custo de distribuir e sincronizar as threads
   representa uma parcela menor do trabalho nas condições observadas.
3. **Como obtivemos o IC de 95%?** A meia largura é t de Student para 9 graus de
   liberdade multiplicado pelo desvio amostral e dividido pela raiz de 10.
4. **Por que o ganho ficou abaixo de oito vezes?** Coordenação, sincronização
   e condições de execução contribuem para a diferença. O experimento não
   isolou a participação de cada fator.
5. **Por que houve uma fração Karp–Flatt levemente negativa?** Em uma configuração,
   o speedup estimado ficou ligeiramente acima de 2× para duas threads. A
   diferença é pequena frente à dispersão observada e a fração é uma métrica
   empírica de desempenho.
6. **A previsão tem utilidade financeira comprovada?** A única amostra avaliada
   favoreceu a persistência. Generalizar exigiria dados de mais dias e ativos
   e validação temporal com parâmetros escolhidos em dados separados.
