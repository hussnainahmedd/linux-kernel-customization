# JugarOS Group 7 — Sanitized build evidence

Zain Ul Hassan (242768), Air University, Islamabad. This publication copy summarizes genuine Part 3 build records. The private development log preserves the original commands, output, local paths and checkpoints. Commands below use the project directory and standard kernel build link in place of machine-specific paths.

## Target and build

The approved guest environment was Ubuntu 26.04.1 LTS on VMware, with four vCPUs, 8 GB configured RAM and a 100 GB disk. This replaced the original Ubuntu 24.04.1 LTS and 60 GB disk plan with the student's approval. The target remained Linux `6.12.121-G7-jugaros`, x86_64, with 4096-byte base pages. The installed, prepared and saved prebuild kernel configurations were byte-identical across the recorded checks.

At Step 35, the authorized build ran `make module` and then `make memtest` from `part3-memory/`, capturing separate logs with `tee` and both statuses through Bash `PIPESTATUS`.

| Command run | Build exit | Capture exit | Elapsed | Verification |
| --- | ---: | ---: | ---: | --- |
| `make module` | 0 | 0 | 3.372 s | CC, MODPOST and LD completed. 57 imports and 58 version CRCs matched the prepared kernel. |
| `make memtest` | 0 | 0 | 0.250 s | GCC 15.2.0 built the x86_64 userspace executable with the Makefile's strict flags. |

Both build logs had zero warnings and errors. The resulting module's vermagic was `6.12.121-G7-jugaros SMP preempt mod_unload modversions`. The SHA-256 of the verified module was `288fe9fb7a3a2af53c51f7b990bbaa416a7989b916351c4891155f3423cb5c99`. The verified userspace executable's SHA-256 was `5123516a63bdabc46498cfef62126f328c3cfe60617c104133d66f24dd6d2dce`.

Step 36.2B recorded a successful authorized `insmod ./memstat.ko`. The out-of-tree, unsigned artifact set the expected OE flags. The proc entry appeared as a root-owned regular file, mode 0600. Batch 3B verified four later insertions and four removals and restored default settings. Batch 5 verified the existing artifacts without rebuilding them. See [acceptance evidence](ACCEPTANCE.md) for the full criterion matrix.
