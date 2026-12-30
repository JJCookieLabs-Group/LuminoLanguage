"""Post-measurement gates; does not alter programs, data, or timing."""
import json
import sys
from pathlib import Path

reports = json.loads(Path(sys.argv[1]).read_text())
failures = []
for mode, label, target in (('1', 'OVM', 30), ('0', 'GVM', 300), ('typed', 'TVM', 300)):
    measured = reports[mode]['total_12']['candidate']
    print(f'{label} total: {measured:.3f} ms (required < {target} ms)')
    if not measured < target:
        failures.append(f'{label} total {measured:.3f} >= {target}')
generic = reports['0']['medians']
for task in ('recurrence', 'branches', 'calls', 'gcd_work'):
    before, after = generic['baseline'][task], generic['candidate'][task]
    ceiling = before * 1.15 + 0.25
    print(f'GVM scalar {task}: {before:.3f} -> {after:.3f} ms, ceiling {ceiling:.3f} ms')
    if after > ceiling:
        failures.append(f'GVM scalar {task} regression')
for task in ('arrays', 'binary_search', 'stack_work'):
    before, after = generic['baseline'][task], generic['candidate'][task]
    print(f'GVM packed {task}: {before:.3f} -> {after:.3f} ms, required <= {before / 2:.3f}')
    if after > before / 2:
        failures.append(f'GVM packed {task}: insufficient speedup')
if failures:
    raise SystemExit('; '.join(failures))
print('PERFORMANCE_GATES_OK')
