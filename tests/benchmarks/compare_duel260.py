"""Alternate baseline/current/Python; compare correctness and report medians."""
import argparse
import json
import os
from pathlib import Path
import platform
import re
import statistics
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument("baseline", type=Path)
parser.add_argument("current", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--samples", type=int, default=3)
parser.add_argument("--intermediate", type=Path)
args = parser.parse_args()
here = Path(__file__).resolve().parent
env = dict(os.environ, LUMINO_LEGACY="0", LUMINO_VM="1", LUMINO_CLVS="1", PYTHONIOENCODING="utf-8")
expected = {
    "is_prime(104729)": ("TRUE", 50000),
    "remove_duplicates": ("[10, 5, 20, 8, 15, 2, 99, 42, 1, 100, 7]", 100000),
    "second_smallest": ("2", 100000),
    "countdown_even(1000)": ("250500", 10000),
    "count_vowels": ("110", 10000),
    "second_largest": ("99", 100000),
}
commands = {
    "baseline": [str(args.baseline.resolve()), str(here / "duel260.lmno")],
    "current": [str(args.current.resolve()), str(here / "duel260.lmno")],
    "python": [sys.executable, str(here / "duel260.py")],
}
if args.intermediate:
    commands["intermediate"] = [str(args.intermediate.resolve()), str(here / "duel260.lmno")]
args.output.mkdir(parents=True, exist_ok=True)
samples = {key: [] for key in commands}
for index in range(args.samples):
    order = ["baseline", "current", "python"]
    if args.intermediate:
        order.insert(1, "intermediate")
    for key in (order if index % 2 == 0 else list(reversed(order))):
        result = subprocess.run(commands[key], env=env, capture_output=True, text=True, encoding="utf-8", timeout=240, check=True)
        (args.output / f"{key}-{index+1}.txt").write_text(result.stdout, encoding="utf-8")
        rows = {}
        for match in re.finditer(r"^(.+?)\s*\|\s*x(\d+)\s*\|\s*résultat = (.*?)\s*\|\s*temps =\s*(\d+\.\d+) ms$", result.stdout, re.M):
            name, repeats, value, elapsed = match.groups()
            name, value = name.strip(), value.strip()
            if key == "python" and value == "True":
                value = "TRUE"
            assert expected[name] == (value, int(repeats)), (key, name, value)
            rows[name] = float(elapsed)
        assert set(rows) == set(expected), (key, rows, result.stdout)
        total = re.search(r"^Temps total\s*\|\s*(\d+\.\d+) ms$", result.stdout, re.M)
        assert total, result.stdout
        rows["total"] = float(total.group(1))
        if key != "python":
            for label, field in [("Boucles optimisées", "optimized_loops"), ("Boucles génériques","generic_loops"), ("Instructions génériques","generic_instructions"), ("Appels rapides","fast_calls"), ("Boucles natives","native_loops")]:
                m = re.search(rf"^{label} : (\d+)$", result.stdout, re.M)
                assert m, result.stdout
                rows[field] = int(m.group(1))
            if key == "current":
                assert rows["optimized_loops"] >= 370000
                assert rows["generic_instructions"] < 20000000
                if args.intermediate:
                    assert rows["fast_calls"] >= 570000
        samples[key].append(rows)
        print(key, index+1, rows, flush=True)
medians = {k: {name: statistics.median([s[name] for s in v]) for name in v[0]} for k,v in samples.items()}
report = {"platform": platform.platform(), "python": sys.version, "samples":samples, "medians":medians,
          "speedups":{name:medians["baseline"][name]/medians["current"][name] for name in [*expected,"total"]}}
if args.intermediate:
    report["speedups_vs_intermediate"] = {name:medians["intermediate"][name]/medians["current"][name] for name in [*expected,"total"]}
    print("SPEEDUPS AGAINST PREVIOUS RUNTIME", json.dumps(report["speedups_vs_intermediate"],indent=2))
(args.output / "results.json").write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding="utf-8")
print(json.dumps(report["speedups"],indent=2))
