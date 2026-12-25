# What the boards send

The boards came without documentation, and their firmware's source is not at hand. Every statement here was found in
the bytes or measured, and names its evidence:

- **[R]** recordings of one board beside a robot: 21, together 6.0 hours or 1.74 million scans, from 18 November to
  12 December 2026.
- **[T]** tests with the same board alone, on 23 and 25 December 2026: at rest, turned by hand in the field of the room,
  with a magnet held over it, and with a wrong baud rate.
- **[B]** two captures from the bench, one of them of a second board: `testdata/board1-channel2.bsr` and
  `testdata/lost-link.bsr`.
- **[DS]** the data sheet of the sensors, ST LIS3MDL, DS9463 rev 7. **[AN]** its application note AN4602 rev 1. Where to
  find them: [vendor/README.md](vendor/README.md).

## The line

Up to four sensor boards are plugged into a central board, which passes their messages on to the PC through a
CP2102 USB adapter: 921600 baud, 8 data bits, no parity, 1 stop bit. Nothing is ever sent to the boards. All numbers
are little-endian.

A lost link looks like noise and not like silence: the open input gives some hundred bytes per second, most of them
`FF`, `FE` and `FD` **[B]**. The adapter never reports a damaged byte: at half the baud rate 38,847 bytes came in 5 s,
none of them in a valid message, and its counter of framing errors stayed at 0 **[T]**. Only the checksums show damage.

The adapter is a full-speed device, which the USB asks once in a millisecond, so a scan has to wait for up to 1 ms. On
an idle PC 48,000 scans were 0.67 ms late on average and 2.0 ms at most, measured from the earliest ones **[T]**. The
wait is no chance: scans come every 12.5 ms, so those with even and with odd numbers wait half a millisecond
differently, and because the clocks of board and USB differ by 7 ppm, the least wait goes through a sawtooth of 0.45 ms
every 74 s. To find the rate of the board's clock from the arrivals takes a recording of some minutes. It was 9 ppm
slow.

## Messages

A sensor board's message is a *frame*. The central board puts each frame into an *envelope* of the same layout:

```
             sync     type   number    length   payload            sum
 envelope    AD 69    AA     channel   u16      one whole frame    u16
 frame       FA 70    type   board     u16      by its type        u16
```

- `channel` is the socket of the central board, counted from 1. `board` is the id that a board gives itself.
- `length` counts the bytes of the payload.
- `sum` is the sum of all bytes from the type to the end of the payload, modulo 65536.

There is no sequence number, no version and no escaping: a sync can also occur inside a payload. A receiver that gets
lost has to try every place, and the sum tells which one was right. A sync by chance can announce a length of up to
65535 bytes, so a receiver should not wait for more than the longest message that exists, 245 bytes.

## Scans

A frame of type `54` is a scan, with a payload of 229 bytes:

```
 ticks u32, then 25 times:   sensor u8   x i16   y i16   z i16   w i16
```

- `ticks` is the board's time since its start, 960 per second. It returns to 0 after 51.8 days.
- `sensor` is 0 to 24. The records come in this order, but nothing depends on it.
- `x`, `y`, `z` are the reading along the sensor's own axes, see *Scale*.
- `w` is of no use: it is x once more, as the chip has it, divided by -8.

A scan comes every 12 ticks, 80 times per second, in all recordings without exception **[R]**. With its envelope it has
245 bytes, so that one board uses 21 % of the line and four use 85 %.

### Readings in a scan

The sensors measure on their own, 38.4 to 41.1 times per second, and the board does not wait for them **[R, T]**. It
sends the last reading of each. A reading is therefore

- **repeated**: 97 % of them are sent twice, the others once or three times. A reading counts as new when any of its
  three numbers changed. Two equal readings in a row cannot be told from a repeat; with the noise of these sensors they
  are rare.
- **old** by 0 to 12.5 ms when a scan first shows it. Together with the time inside the chip and the boards it arrives
  about 14 ms after the moment it describes: the readings lag 13.6 ms (sd 0.2 ms, 12 swings) behind the gyroscope of an
  IMU that moved with the magnet **[R]**.
- **torn**, rarely: 0.13 % of the new readings have z, or y and z, of a new measurement and the rest of the one before.
  The next scan shows the new one whole, in every case.

## Scale

**8000 counts are 1 gauss (100 µT).** The chip itself gives 6842 counts per gauss in its range of ±4 gauss (**[DS]**
table 2). The board multiplies its numbers by 8000 / 6842 = 1.1692 and drops the fraction. Two observations show the
factor, independently of each other:

- `w` holds x before the multiplication. Compared with `x` it gives a factor of 1.1693 **[T]**.
- Whole numbers times 1.1692 leave gaps. 21.4 million new readings keep to these gaps, with two exceptions **[R]**.
  Other factors would let only 33 to 70 % of x and y do so.

The numbers alone do not tell the chip's range: at ±8 gauss the factor would be the same and a count twice as much. Two
comparisons with a known field do **[T]**:

| Compared with | Counts per gauss |
|---|---|
| the magnetometer of a phone, turned in the same room as the board | 7768 ± 353 |
| a magnet of known size and grade (6 mm by 6 mm, N42), held over the board | 7553 ± 243 |

So the chips run at ±4 gauss. The true scale can be a few percent below 8000: the data sheet gives a typical value and
no limits. The programs have an option for another scale, `--counts-per-gauss`.

## Range

**From 27223 counts (3.4 gauss) on, a number has two meanings.** The chip counts up to 32768, which the board makes
38313. This does not fit into 16 bits, and the board does not limit it: beyond 32767 the number comes out 65536 lower,
with the other sign (**[T]**, `testdata/overflow.bsr`). So -27223 is also what +38313 looks like. A receiver should not
use a reading with a number of that size.

## Noise

Of one reading at rest, median of the 25 sensors, in µT rms:

| | x | y | z |
|---|---|---|---|
| the board alone **[T]** | 0.35 | 0.36 | 0.30 |
| the board beside the robot, three recordings **[R]** | 0.39 to 0.47 | 0.43 to 0.45 | 0.31 to 0.33 |
| the chip in its best mode, given at ±12 gauss (**[DS]** table 2) | 0.32 | 0.32 | 0.41 |

x and y run one performance mode below z: they use only every second count of the chip, and z is measured 1.6 ms later,
which is the difference between the conversion times of the modes "high" and "ultra-high" (**[AN]** table 9).

Beside the robot some axes have two to four times the usual noise, and not the same ones on every day. Away from it
none has, so the sensors are in order.

## Where the sensors are

Seen from the side of the sensors, with the processor at the upper left corner:

```
  processor
     0   1   2   3   4        x of every sensor points up,
     5   6   7   8   9        y to the right,
    10  11  12  13  14        z into the board, away from the viewer.
    15  16  17  18  19
    20  21  22  23  24        30 mm from row to row, 25 mm from column to column
```

The axes are those of the numbers as sent. Two measurements with a magnet, moved by a robot **[R]** and by hand
**[T]**, agree on them. Single sensors are tilted by up to 2 degrees, and x and y of every sensor sense in directions
that are 94 degrees apart, not 90. The data sheet does not mention this.
