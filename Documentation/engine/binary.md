# Binary identity

Snapshot `requiem-098854d13642f0e0`. All three PE headers report x86 PE32 and preferred base `0x400000`. See [reproduction](../testing.md).

| Module | SHA-256 |
|---|---|
| D3D.exe | `18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6` |
| 3DFX.exe | `a79ab84b69cd79cc8a137d93831d0c550b04d6e11960b8215beb6c024a171947` |
| Requiem.exe | `acec496c0ec9013f686e57033c4d5c7565dd980cd44e9c58f65aae8ab46383db` |

The snapshot ID abbreviates the manifest SHA-256. It covers executables, presets and archive names only. Use full module hashes for runtime identity.
