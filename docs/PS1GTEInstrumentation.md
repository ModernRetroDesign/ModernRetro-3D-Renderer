# PS1 GTE instrumentation

Checked overlays in `ps1/cpu/interpreter-gte.cpp` place an RAII observation around RTPS and RTPT. `NativePs1.cpp` reads the real GTE data/control accessors before RTP arithmetic and after the operation's epilogue. The getters were inspected for side effects; they return register values without changing GTE execution. The observation occurs after the operation prologue, so the before-image FLAG has already been cleared by the original implementation.

Each of at most 512 records has 132 little-endian words: instruction, PC, operation sequence and preceding GPU primitive count; then 32 control and 32 data registers before execution, followed by 32 control and 32 data registers after execution. The records include input vectors, rotation/translation, light/color matrices, projection H/OFX/OFY, screen/depth FIFOs, IR/MAC and final flags. The implemented observation triggers are RTPS/RTPT; standalone lighting operations are not independently instrumented.

The included game executes 80 RTPS operations over ten sets of eight world vertices, followed by one independent RTPT fixture over three distinct inputs. Tests check actual RTPT FIFO outputs. That diagnostic operation has no invented one-to-one GPU/object association. GPU packets record how many GTE operations preceded submission, which is ordering evidence, not a universal matching algorithm.

For the exact fixture, input units are 1/32 world unit, rotation is Q12, and the matrix is explicitly a view transform over world input vectors. The extractor validates the first 80 operation identities, sequence, common transform and world inputs against independently recorded ROM metadata. A different executable hash, unexpected matrix, ambiguous screen match, truncation or changed input rejects verified reconstruction. No generic model/view decomposition or arbitrary commercial-game camera recovery is claimed.

See [camera reconstruction](PS1CameraReconstruction.md) and [primitive recovery](PS1PrimitiveReconstruction.md).
