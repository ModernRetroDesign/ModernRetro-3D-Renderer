# Memory discovery

Open a cartridge, enable **Game analysis (F9)**, and select an adapter region. CPU addresses, physical offsets, selected banks and mirrors are not interchangeable. Search offsets are relative to the named region. Choose a window, alignment, width, byte order, interpretation, scale and bias.

Initial scans accept unknown, equal, not equal or range. Refinements add changed/unchanged, increased/decreased, increased/decreased by an exact amount, range, and equality/difference from the original baseline. Exact 64-bit integers remain integers. Signed/unsigned integers, float32/64, fixed point, masks, booleans and exact byte sequences are supported. Nonfinite floats are excluded. Masks apply before sign extension; choose the storage interpretation explicitly.

Searches operate on owned snapshots and retain compact offsets. The UI advances 4,096 operations per render, exposes progress/CPU time/truncation, and can cancel a refinement while retaining its published results. A new initial scan starts a new experiment. Ranking displays at most 4,096 rows; refine large result sets before interpreting their order.

Signal Yard's test initially scans all 2,048 bytes of CPU RAM with no telemetry address. Right/left, release/settle and still trials repeated twice leave two candidates. Only afterward does the independent oracle identify offset 0x309, ranked second. Finish the actual Game Boy boot before labeling its observations as gameplay. See [coordinates](CoordinateDiscovery.md), [scoring](CandidateScoring.md) and [limits](SecurityAndResourceLimits.md).

