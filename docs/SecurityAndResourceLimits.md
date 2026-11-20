# Analysis security and resource limits

Analysis is local/read-only with respect to emulator memory. Rules are data. Adapter calls stay on the owner thread; workers may only consume copies. Current UI work is incremental on that thread. Imports do not authorize ROM loading or core-configuration changes.

| Resource | Default / ceiling |
| --- | --- |
| Snapshot | 16 MiB / 64 MiB; 64 selections |
| Candidates | 1,048,576 / 4,194,304, explicit truncation |
| Search history | 16 snapshots / 64 MiB; ceiling 64 / 256 MiB |
| Advance | UI 4,096; API maximum 65,536 operations |
| Ranking / graphics trajectories | 4,096 rows / 64 |
| Observations / retained tracks | 256 / 1,024 |
| Rules / total objects / reads | 64 / 256 / 4,096 |
| Pointer depth / animation rules / conditions | 8 / 32 per object / 16 per list |
| Recording | 4,096 frames; 64 MiB default / 256 MiB ceiling |
| General JSON | 16 MiB, depth below 32, 250,000 parser events |
| Decoder / Studio JSON | 256 KiB / 4 MiB |
| Export staging | 512 files / 32 MiB total / 16 MiB each |

History budgets cover retained snapshots; baseline/current, experiment and recording ownership are additional bounded consumers. Callers can retain their own snapshots; there is no global process-memory sandbox. Recording byte budget measures RAM payload rather than allocator/metadata overhead.

Files reject duplicate keys, malformed values, unknown versions/fields, excessive counts and unsafe paths. Writes require relative JSON under a canonical root, reject linked parents/destinations and hard-linked targets, and use exclusive temporary files, flush and per-file rename. Bundle exceptions restore old files. This is not crash-atomic multi-file publication or protection against a hostile process racing paths.

Asset loading uses the established confined/bounded loaders. No host pointer dereference, script, network asset resolution or emulator write occurs. Default exports omit raw RAM/images/audio/ROM; explicitly included RAM still requires sharing judgment.

