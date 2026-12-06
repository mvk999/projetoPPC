import argparse
import csv
import os
import platform
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SIZES = (4096, 16384, 65536)
QUERIES = 4096


def main():
    parser = argparse.ArgumentParser(description="Executa 10 repetições por configuração.")
    parser.add_argument("--max-threads", type=int, choices=(1, 2, 4, 8), default=8)
    parser.add_argument("--saida", type=Path, default=ROOT / "resultados")
    args = parser.parse_args()
    destination = args.saida.resolve()
    destination.mkdir(parents=True, exist_ok=True)
    affinity = sorted(os.sched_getaffinity(0))
    env = dict(os.environ, OMP_PLACES="cores", OMP_PROC_BIND="close", OMP_DYNAMIC="false")
    cpu = subprocess.check_output(["lscpu"], text=True, env=dict(env, LC_ALL="C"))
    compiler = subprocess.check_output(["g++", "--version"], text=True).splitlines()[0]
    memory = Path("/proc/meminfo").read_text().splitlines()[0]
    plan = f"{compiler}\n{platform.platform()}\n{memory}\nCPUs disponíveis: {affinity}\n"
    plan += "\n".join(f"{key}={env[key]}" for key in ("OMP_PLACES", "OMP_PROC_BIND", "OMP_DYNAMIC"))
    (destination / "ambiente.txt").write_text(plan + "\n\n" + cpu, encoding="utf-8")

    measurements = []
    for n in SIZES:
        print(f"Medindo {n:,} janelas de histórico × {QUERIES:,} consultas", flush=True)
        result = subprocess.run(
            [ROOT / "build/knn", ROOT / "dados/btcusdt_1s.csv", str(n), str(QUERIES),
             destination / f"previsoes_{n}.csv", str(args.max_threads)],
            env=env, check=True, capture_output=True, text=True,
        )
        reader = csv.DictReader(result.stdout.splitlines())
        measurements.extend(reader)
    with (destination / "tempos.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(measurements[0]))
        writer.writeheader()
        writer.writerows(measurements)


if __name__ == "__main__":
    main()
