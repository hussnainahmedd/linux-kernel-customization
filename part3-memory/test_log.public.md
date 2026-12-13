# JugarOS Group 7 — Sanitized runtime evidence

Zain Ul Hassan (242768), Air University, Islamabad. This publication copy summarizes genuine measurements and preserves the distinction between runtime and deterministic checks. Private originals retain full logs, exact machine-specific paths, process identifiers, addresses and the manifests.

| Checkpoint | Result |
| --- | --- |
| Initial proc read, Step 36.3 | Total RAM was 1,891,061 pages (7,564,244 KiB), matching native MemTotal. The report showed no selection. |
| PID validation, Step 36.5B | The harness passed 18 assertions with zero failures and skips. The earlier run expected EINVAL for overlong input, but got E2BIG. The corrected harness checked E2BIG. |
| File-backed major faults, Step 36.7B.5 | Native and module major faults each increased by 512. An earlier raw-ring capture failed because `dmesg --raw --color=never` combined incompatible options. The corrected run used `dmesg --raw`. |
| Multithreaded minor faults, Step 36.8B.3 | Controlled worker increments were 1,024 and 2,048 faults. The native and module process-wide counters agreed and retained the contributions after thread exit. |
| Stages and allocation failure, Steps 36.9B.3 and 36.10C | Five cumulative stages reached 10, 20, 40, 80 and 100 MiB. Normal cleanup unmapped 5/5 mappings. Two bounded allocation-failure attempts each returned ENOMEM at stage 4 and unmapped 3/3 mappings. The first pipeline's outer status formatting printed a literal reference. The corrected second attempt captured controller and tee exit 0. |
| Boundaries and cooldown, Steps 36.11–36.12 | Deterministic 80 MiB inputs 20,479/20,480/20,481 pages passed the strict boundary comparison. Four live warnings had gaps of 5.144663, 8.166295 and 8.192897 seconds. Exact equality reset was verified deterministically. |
| Access, VMA caps and lifecycle, Batch 3A and 3B | Direct and passed descriptor denials passed. Native ordinary and module full counts agreed at 61/252/61. Display counts were 61/128/61 at cap 128 and 16/16/16 at cap 16, with exact agreement for displayed ranges and permissions. Replacement during polling emitted no stale warning. Natural numeric PID reuse was unobserved. The exact internal exit-overlapping worker sample was not traced. |
| Reload and parameter validation, Batch 3B | At 40 MiB, low/high/low RSS was 3,250/16,562/3,250 pages around a 10,240-page boundary. The journal and ring corroborated one warning. Exact 40 MiB equality was verified deterministically in Batch 4. All twelve invalid parameter insertions exited 1 with attributable kernel diagnostics. |
| Removal and final health, Batch 3B | Four successful removals and four successful insertions. Both held-handle tests returned ENOENT for a new open, EIO for an old read and EINVAL for an old seek. No worker warnings appeared in the two post-removal challenge windows. Final defaults were 80 MiB, 1,000 ms and 128 displayed VMAs with a fresh unselected report. |

The relevant captured diagnostic windows show no newly observed serious module-related diagnostics. This finding is bounded to the captured windows. [Internal acceptance](ACCEPTANCE.md) finished at **34 passed, 0 failed and 0 pending**. The instructor assigns the course grade separately.
