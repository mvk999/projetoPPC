import argparse
import csv
import hashlib
import io
from pathlib import Path
from urllib.request import urlopen
from zipfile import ZipFile

NAME = "BTCUSDT-1s-2024-06-01"
URL = f"https://data.binance.vision/data/spot/daily/klines/BTCUSDT/1s/{NAME}.zip"
SHA256 = "2c894a52e1e02c877ee47c9fee37200c4048294704be8c9c7d558ee620f99d55"
ROOT = Path(__file__).resolve().parents[1]
EXPECTED_START = 1717200000000
EXPECTED_ROWS = 86400


def main():
    parser = argparse.ArgumentParser(description="Extrai timestamp e fechamento dos candles.")
    parser.add_argument("--zip", type=Path, help="arquivo original já baixado")
    args = parser.parse_args()
    if args.zip:
        original = args.zip.read_bytes()
    else:
        with urlopen(URL, timeout=60) as response:
            original = response.read()
    if hashlib.sha256(original).hexdigest() != SHA256:
        raise ValueError("SHA-256 diferente do arquivo publicado pela Binance")

    with ZipFile(io.BytesIO(original)) as archive:
        with archive.open(f"{NAME}.csv") as raw:
            rows = list(csv.reader(io.TextIOWrapper(raw, encoding="utf-8")))
    if len(rows) != EXPECTED_ROWS or any(
        int(row[0]) != EXPECTED_START + i * 1000 for i, row in enumerate(rows)
    ):
        raise ValueError("série fora da cobertura de 86.400 segundos esperada")

    target = ROOT / "dados" / "btcusdt_1s.csv"
    target.parent.mkdir(exist_ok=True)
    with target.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("timestamp_ms", "close"))
        writer.writerows((row[0], row[4]) for row in rows)
    print(f"{len(rows)} fechamentos em {target}")


if __name__ == "__main__":
    main()
