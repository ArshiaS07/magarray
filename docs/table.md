# The table of magarray-decode

Text with commas, in SI units. The first line has the names of the columns, every other line is one measurement of one
sensor:

```
sent [ns],received [ns],sensor,field_x [T],field_y [T],field_z [T],clipped
333850000000,1103683214315,2,3.16375e-05,-5.8075e-05,1.125e-05,0
```

| Column | |
|---|---|
| `sent` | when the board sent it, by the board's clock, which begins at 0 when the board starts |
| `received` | when it had arrived, by the steady clock of the PC. It has no fixed relation to the time of day |
| `sensor` | 32 × board + sensor, so that the numbers of several boards differ. Board 0 has 0 to 24 |
| `field_x` … `field_z` | along the sensor's own axes, as read: 8000 counts are 1 gauss (100 µT), without a calibration |
| `clipped` | the axes at which the field was stronger than 3.4 gauss: 1 for x, 2 for y, 4 for z, or their sum |

- **`sent` is not when the field was measured.** That was about 14 ms before `received`, see
  [protocol.md](protocol.md#readings-in-a-scan).
- **The number on a clipped axis is of no use.** It can even have the wrong sign.
- The rows of one board stand in the order of time, those of the next board follow behind them.

## What is not in the table

The board sends most readings twice, and a few torn in two, see [protocol.md](protocol.md#readings-in-a-scan). Both are
left out and counted. The counts go to the screen, a name and a value in each line:

```
started: 2026-12-07 15:22:30 UTC
scans: 60276
lost scans: 0
damaged messages: 0
rows: 751162
clipped: 0
repeated: 754751
torn: 987
```

`rows`, `repeated` and `torn` together are 25 for each scan. All readings of the first scan count as repeated, because
nobody can know how old they are.

If a board was started again during the recording, its rows end there, because its clock begins at 0 again. One more line
says so: `board 0 ends at its restart after [s]: 312.4`.
