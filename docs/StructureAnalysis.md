# Pointer and structure analysis

Locations contain region, offset and optional bank. Pointer steps specify unsigned width/order, mask, displacement, target address base, region and bank. Following checks overflow/underflow, windows, unavailable banks, cycles and depth eight. All reads use copied memory; chains cannot invoke host code or write memory.

The pointer-candidate API scans an explicit window, capped at 65,536 alignment units and 4,096 results. Repeated-stride discovery accepts up to 4,096 correlated offsets, proposes at least three slots, and caps stride at 4,096, count at 256 and proposals at 64. Spacing supports a hypothesis, not proof of an array.

The object form exposes count/stride and field pointer chains. Array inspection evaluates authored x/y/z, activity, identity, appearance and classification fields against stride/window bounds. IDs become trusted only after layout review. Dynamic class selection uses separate conditional rules over a typed type field; the VM does not guess C++ layouts.

An original unit fixture supplies five 24-byte records and tests stride evidence, activity, identity and bounds. Pointer tests cover unavailable targets, cycles and oversized requests. These synthetic algorithm tests are distinct from live coordinate experiments. Automatic general pointer-chain inference, disassembly and unrestricted expressions remain unsupported.

