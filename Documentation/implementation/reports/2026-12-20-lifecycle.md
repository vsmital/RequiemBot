# 2026-12-20 — D3D multiplayer trace

`python tools/check-lifecycle.py` verified two resource labels, 24 direct calls and eight table entries on the [snapshot](../../engine/binary.md). The preset switch yielded 1 for DM7.mpc and 0 for the other seven files.

MSVC disassembly and PE cross-references support the [lifecycle candidates](../../engine/lifecycle.md). No runtime observation, ABI promotion or 3DFX extrapolation.
