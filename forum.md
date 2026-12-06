# Texto para o fórum

**Grupo:** Arthur Soares Marques, Lana da Silva Miranda e Marcos Vinícius Pereira.

**Tema 9:** Processamento de séries temporais financeiras de alta frequência para
projetar variações de preço, no cenário proposto para a plataforma de investimentos
do Nubank.

**Algoritmo:** Regressão por k vizinhos mais próximos (k-NN). A partir dos retornos mais
recentes, o programa busca no histórico as janelas mais semelhantes e usa os retornos
seguintes aos vizinhos para estimar a próxima variação. Vamos implementar uma versão
sequencial e outra em C++ com OpenMP, que distribui as consultas entre as threads.
Mediremos o desempenho com diferentes tamanhos de histórico e quantidades de threads,
usando fechamentos reais de BTC/USDT a cada segundo.
