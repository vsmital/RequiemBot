# Deathmatch data

[Snapshot](binary.md) observations, confirmed by matching preset lines to installed filenames.

| Gamers preset | Map names in file order |
|---|---|
| DM1.mpc | DM1 |
| DM2.mpc | DM2, DM3, DM4, DM5, DM6, DM7 |
| DM3.mpc through DM7.mpc | One matching name each |
| DMALL.mpc | DM1, DM2, DM3, DM4, DM5, DM6, DM7 |

All seven names match `Maps/dm1.jam` through `Maps/dm7.jam` among 82 JAM files. Line 2 matches the number of names starting at line 3 in all eight files. Ten numeric lines follow. Their meanings and runtime rotation behavior remain unverified.

[Wildcard references](symbols.md) establish file discovery candidates. A filename alone cannot establish active deathmatch or host authority.
`python tools/dm1-ladders.py vendor/dm-test/Maps/dm1.jam` finds candidate ladders (2170,980,1516) and (2466,980,1432). Final DCL block at 0x46ce3, 1699700 decoded bytes. Six 1 by 4 crossbars at Y 983–984 through 1003–1004. Upper platforms extend toward negative X.

DM3 JAM float triples near X 2008-2010 and Z 1726-1733 repeat at Y 983-984 through 1039-1040 every eight units. [Local DM3 traces](../implementation/reports/2026-12-21-routes.md) confirm ladder contact and ascent from Y 976 to 1040 near X 2017, Z 1728.

### Additional ladder geometry

`python tools/dm1-ladders.py --scan vendor/dm-test/Maps/dm2.jam`

The final DCL block contains XYZ points at paired heights Y and Y+1 every four units. [Recorded climbs](../implementation/reports/2026-12-23-climbs.md) confirm these three crossings.

| Map | X | Z | First to last rung base Y | Floor to landing Y | Approach |
|---|---|---|---|---|---|
| DM2 | 2039-2040 | 1630-1634 | 949-985 | 944 to 988 | +X |
| DM2 | 2076-2080 | 1470-1471 | 989-1021 | 988 to 1024 | -Z |
| DM4 | 1980-1984 | 1558-1560 | 1036-1048 | 1034 to 1054 | +Z |

DM6 gave no matching group of four or more points with four paired heights at spacing 4 or 8 within X 1200-3000, Y 800-1250 and Z 1000-2800. Other geometry may escape this heuristic.

## DM7 vertical access

[Continuous bot positions](../implementation/reports/2026-12-23-walkway.md) confirm travel both ways between (2017,1024,1624) and (1987,1040,1623). JAM vertices with three-unit spacing mark two ladders. [Recorded climbs](../implementation/reports/2026-12-23-corridors.md) confirm travel from Y 1024 to 1040 toward +Z at XZ (1960,1471.5) and toward -Z at (2072,1520.5).
