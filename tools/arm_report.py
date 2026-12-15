"""Generate the CSVs, TeX tables and figures from one validated matrix."""
import argparse
import csv
import json
import shutil
from statistics import mean

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LinearSegmentedColormap

from arm_metrics import JOBS, POLICIES, OUT, PUBLISHED, ROOT, SAMPLES, read_samples

LABELS = ["RR", "MLFQ", "V1", "V2", "Bandit"]
INK, TEAL, BLUE = "#1a2943", "#007d70", "#5347b8"
plt.rcParams.update({"font.size": 11, "text.color": INK, "axes.labelcolor": INK,
                     "xtick.color": INK, "ytick.color": INK, "axes.edgecolor": "#dbe1e8",
                     "axes.spines.top": False, "axes.spines.right": False})


def csv_file(path, records):
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(dict.fromkeys(k for row in records for k in row)), lineterminator="\n")
        writer.writeheader()
        for record in records:
            writer.writerow({k: round(v, 3) if isinstance(v, float) else v
                             for k, v in record.items()})


def table(path, lines):
    path.write_text("".join(" & ".join(map(str, line)) + r" \\" + "\n" for line in lines))


def headline(rows, key):
    return [[rows[j, p][key] for p in POLICIES] for j in JOBS]


def matrix(rows, path):
    fig, axes = plt.subplots(1, 2, figsize=(10, 4.4), layout="constrained")
    for ax, key, title, color in zip(axes, ("events", "dispatches"),
            ("Trace records", "Successful dispatches"), (BLUE, TEAL)):
        values = headline(rows, key)
        # Scale each workload separately. A global scale would mask almost
        # all differences outside wolf, which includes 100 sleeps.
        ratios = [[x/max(row) for x in row] for row in values]
        cmap = LinearSegmentedColormap.from_list("scale", ["#f6f8fc", color])
        ax.imshow(ratios, cmap=cmap, vmin=0, vmax=1, aspect="auto")
        ax.set_xticks(range(5), LABELS)
        ax.set_yticks(range(8), JOBS)
        ax.set_title(title, loc="left", color=INK, weight="bold", pad=12)
        ax.tick_params(length=0, pad=7)
        for i, row in enumerate(values):
            for k, value in enumerate(row):
                ax.text(k, i, str(value), ha="center", va="center",
                        color="white" if ratios[i][k] > .57 else INK)
    fig.savefig(path, dpi=180)
    plt.close(fig)


def costs(summary, path):
    fig, ax = plt.subplots(figsize=(9.6, 3.5), layout="constrained")
    for key, side, label, color in (("all", -.18, "All calls, including misses", BLUE),
                                    ("hits", .18, "Successful picks only", TEAL)):
        bars = ax.barh([k+side for k in range(5)], [s[key] for s in summary], .32,
                       color=color, label=label)
        ax.bar_label(bars, padding=4, fmt="%.1f", fontsize=10)
    ax.set_yticks(range(5), LABELS)
    ax.invert_yaxis()
    ax.margins(x=.15)
    ax.set_xlabel("Emulated PMU cycles per call")
    ax.legend(ncol=2, loc="lower left", bbox_to_anchor=(0, 1), frameon=False)
    fig.savefig(path, dpi=180)
    plt.close(fig)


def transition(rows, path):
    fig, ax = plt.subplots(figsize=(9.6, 3.1), layout="constrained")
    for p, color in (("mlfq", TEAL), ("v2", BLUE), ("rr", "#68768c")):
        # Show only full, preempted bursts. The EXIT tail can be shorter
        # than the assigned allotment and is retained in the trial CSV.
        seq = rows["flipper", p]["bursts"][:-1][:7]
        ax.plot(range(1, len(seq)+1), seq, marker="o", lw=2.4, color=color,
                label="RR, V1, Bandit" if p == "rr" else p.upper())
    ax.axhline(5, color=INK, lw=.8, ls="--", zorder=0)
    ax.set(xlabel="Burst after the first CPU preemption", ylabel="Ticks",
           xticks=range(1, 8), yticks=[1, 2, 4, 5, 8], ylim=(0, 9))
    ax.legend(loc="upper right", frameon=False)
    fig.savefig(path, dpi=180)
    plt.close(fig)


def render(source, dest, sample):
    rows, trials, info = sample
    dest.mkdir(parents=True, exist_ok=True)
    if source != dest / SAMPLES:
        shutil.copyfile(source, dest / SAMPLES)
    (dest / "machine.json").write_text(json.dumps(info, indent=2) + "\n")
    csv_file(dest / "trials.csv", trials)
    csv_file(dest / "matrix.csv", [dict(workload=j, policy=p, **rows[j, p])
                                   for j in JOBS for p in POLICIES])
    # Equal workload weight prevents the long sleeping and concurrent
    # cases from dominating the cost of a typical policy lookup.
    summary = []
    for p in POLICIES:
        group = [rows[j, p] for j in JOBS]
        summary.append(dict(policy=p, all=mean(r["cycles_per_call"] for r in group),
                            hits=mean(r["cycles_per_hit"] for r in group),
                            events=sum(r["events"] for r in group),
                            dispatches=sum(r["dispatches"] for r in group),
                            preempts=sum(r["preempts"] for r in group),
                            adapt=rows["flipper", p]["adapt"]))
    csv_file(dest / "summary.csv", summary)
    table(dest / "summary.tex",
          [[label, r["events"], r["dispatches"], r["preempts"], f"{r['all']:.1f}",
            f"{r['hits']:.1f}", r["adapt"] or "--"] for label, r in zip(LABELS, summary)])
    table(dest / "counts.tex", [[j.replace("_", r"\_")] + [
        f"{rows[j,p]['events']} / {rows[j,p]['preempts']}" for p in POLICIES] for j in JOBS])
    for name, plot, data in (("matrix", matrix, rows), ("overhead", costs, summary),
                             ("adaptation", transition, rows)):
        plot(data, dest / f"{name}.png")
    print(f"Generated {len(rows)} cells from {len(trials)} boots in {dest.relative_to(ROOT)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--publish", action="store_true", help="promote a complete new run")
    group.add_argument("--archived", action="store_true", help="replay the checked-in serial logs")
    args = parser.parse_args()
    source = PUBLISHED if args.archived else OUT
    dest = PUBLISHED if args.publish else OUT / "report"
    one = read_samples(source / SAMPLES, 1)
    two = read_samples(source / "smp" / SAMPLES, 2)
    for key in ("kernel_sha256","system_sha256","qemu","host"):
        if one[2][key]!=two[2][key]:
            raise ValueError("different builds or hosts across matrices")
    render(source/SAMPLES,dest,one)
    render(source/"smp"/SAMPLES,dest/"smp",two)
    table(dest/"paired.tex",[[label]+[sample[0][job,p][key]
          for job,key in (("concurrent","elapsed_ticks"),("forker","dispatches"),
                          ("forker","elapsed_ticks")) for sample in (one,two)]
          for label,p in zip(LABELS,POLICIES)])
