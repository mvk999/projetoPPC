# Dados de mercado

BTC/USDT à vista, Binance, 1º de junho de 2024 (UTC). Um fechamento por segundo,
86.400 observações, de 00:00:00 a 23:59:59. O CSV usado pelo programa mantém apenas
o instante de abertura do candle em milissegundos e seu fechamento.

- [Documentação do acervo público](https://github.com/binance/binance-public-data)
- [Arquivo original do dia](https://data.binance.vision/data/spot/daily/klines/BTCUSDT/1s/BTCUSDT-1s-2024-06-01.zip)
- [Checksum oficial do dia](https://data.binance.vision/data/spot/daily/klines/BTCUSDT/1s/BTCUSDT-1s-2024-06-01.zip.CHECKSUM)

Na raiz do projeto, rode `make dados`. O script confere o hash oficial do ZIP e
a continuidade dos timestamps. Com o ZIP já baixado, use
`python3 scripts/preparar_dados.py --zip /caminho/BTCUSDT-1s-2024-06-01.zip`.
