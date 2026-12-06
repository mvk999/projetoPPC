import argparse
from collections import defaultdict
import csv
import math
from pathlib import Path
from statistics import mean, stdev

ROOT = Path(__file__).resolve().parents[1]
T_95_DF9 = 2.262157
BASIS_POINTS = 10000


def read_rows(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def write_rows(path, rows):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def performance(directory):
    timings = defaultdict(dict)
    for row in read_rows(directory / "tempos.csv"):
        key = (int(row["historico"]), row["modo"], int(row["threads"]))
        index, duration = int(row["rodada"]), float(row["segundos"])
        if index in timings[key] or not math.isfinite(duration) or duration <= 0:
            raise ValueError(f"medição inválida para {key}, rodada {index}")
        timings[key][index] = duration
    summary = []
    for (n, mode, threads), rounds in sorted(timings.items(), key=lambda item: (
        item[0][0], item[0][1] != "sequencial", item[0][2]
    )):
        if set(rounds) != set(range(1, 11)):
            raise ValueError(f"a configuração {(n, mode, threads)} precisa de 10 rodadas")
        duration = mean(rounds.values())
        sd = stdev(rounds.values())
        margin = T_95_DF9 * sd / math.sqrt(10)
        serial = mean(timings[n, "sequencial", 1].values())
        speedup = serial / duration
        efficiency = speedup / threads
        fraction = (1 / speedup - 1 / threads) / (1 - 1 / threads) if threads > 1 else ""
        summary.append(dict(historico=n, modo=mode, threads=threads, media_s=duration,
                            desvio_s=sd, ic95_inferior_s=duration-margin,
                            ic95_superior_s=duration+margin, margem95_s=margin,
                            speedup=speedup, eficiencia=efficiency, karp_flatt=fraction))
    return summary


def quality(directory, sizes):
    quality_rows = []
    common_targets = None
    for n in sizes:
        rows = read_rows(directory / f"previsoes_{n}.csv")
        targets = [(row["timestamp_ms"], float(row["observado"])) for row in rows]
        if common_targets is not None and targets != common_targets:
            raise ValueError("os tamanhos de histórico devem usar as mesmas consultas")
        common_targets = targets
        observed = [value for _, value in targets]
        estimated = [float(row["knn"]) for row in rows]
        for model, predictions in [("knn", estimated), ("persistencia", [0.0] * len(rows))]:
            errors = [p - y for p, y in zip(predictions, observed)]
            quality_rows.append(dict(
                historico=n, modelo=model, consultas=len(rows),
                mae_pb=BASIS_POINTS * mean(abs(error) for error in errors),
                rmse_pb=BASIS_POINTS * math.sqrt(mean(error**2 for error in errors)),
            ))
    return quality_rows


def plot(directory, summary):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import PercentFormatter

    plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 9, "pdf.fonttype": 42})
    fig, axs = plt.subplots(2, 2, figsize=(7.6, 5.4), layout="constrained")
    time, speed, efficiency, fraction = axs.flat
    sizes = sorted({r["historico"] for r in summary})
    thread_counts = sorted({r["threads"] for r in summary})
    speed.plot(thread_counts, thread_counts, color=".65", linestyle=":", label="Ideal")
    efficiency.axhline(1, color=".65", linestyle=":")
    fraction.axhline(0, color=".65", linestyle=":")
    for n, (color, marker, line) in zip(sizes, [(".12", "o", "-"), (".32", "s", "--"), (".50", "^", "-.")]):
        rows = [r for r in summary if r["historico"] == n and r["modo"] == "openmp"]
        p = [r["threads"] for r in rows]
        label = format(n, ",").replace(",", ".")
        time.errorbar(p, [r["media_s"] for r in rows], yerr=[r["margem95_s"] for r in rows],
                      color=color, marker=marker, linestyle=line, capsize=3, label=label)
        serial = next(r for r in summary if r["historico"] == n and r["modo"] == "sequencial")
        time.errorbar([0], [serial["media_s"]], yerr=[serial["margem95_s"]],
                      color=color, marker=marker, fillstyle="none", capsize=3)
        speed.plot(p, [r["speedup"] for r in rows], color=color, marker=marker, linestyle=line)
        efficiency.plot(p, [r["eficiencia"] for r in rows], color=color, marker=marker, linestyle=line)
        fraction.plot(p[1:], [r["karp_flatt"] for r in rows[1:]], color=color, marker=marker, linestyle=line)

    panels = [
        (time, "(a) Tempo médio e IC de 95%", "Tempo (s)", [0, *thread_counts]),
        (speed, "(b) Speedup", "Speedup (×)", thread_counts),
        (efficiency, "(c) Eficiência", "Eficiência", thread_counts),
        (fraction, "(d) Fração de Karp–Flatt", "Fração e", thread_counts[1:]),
    ]
    for axis, title, ylabel, ticks in panels:
        axis.set(title=title, ylabel=ylabel, xlabel="Threads OpenMP")
        axis.set_xticks(ticks, ["Seq." if p == 0 else str(p) for p in ticks])
        axis.grid(axis="y", color=".88", linewidth=.6)
        axis.spines[["top", "right"]].set_visible(False)
    time.set_yscale("log")
    efficiency.yaxis.set_major_formatter(PercentFormatter(1, decimals=0))
    fraction.yaxis.set_major_formatter(PercentFormatter(1, decimals=1))
    time.legend(title="Janelas", loc="best", fontsize=8, title_fontsize=8, framealpha=.95)
    speed.legend(loc="best", fontsize=8)
    for suffix in ("png", "pdf"):
        fig.savefig(directory / f"desempenho.{suffix}", dpi=300)
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description="Calcula desempenho e erro de previsão.")
    parser.add_argument("--resultados", type=Path, default=ROOT / "resultados")
    parser.add_argument("--sem-grafico", action="store_true")
    args = parser.parse_args()
    summary = performance(args.resultados)
    sizes = sorted({r["historico"] for r in summary})
    write_rows(args.resultados / "metricas.csv", summary)
    write_rows(args.resultados / "qualidade.csv", quality(args.resultados, sizes))
    if not args.sem_grafico:
        plot(args.resultados, summary)


if __name__ == "__main__":
    main()
