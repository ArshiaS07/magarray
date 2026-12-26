# magarray

Reads what a board of 25 magnetometers sends (5 × 5 ST LIS3MDL, 80 scans per second).

- `magarray-view` shows a recording in a window, also while it is being made.
- `magarray-info` tells in text what is in a recording and how each sensor did.
- `magarray-decode` writes a recording as a table with a row for each measurement, in tesla.
- The library turns the bytes into scans, for other programs.

![The window while a magnet comes down on the middle of the board](docs/magarray-view.png)

## Build

Linux, a C++23 compiler (tested with GCC 15 and Clang 21), CMake 3.25, Ninja. On Ubuntu 26.04:

```
sudo apt install g++ cmake ninja-build libgtest-dev libgmock-dev qt6-base-dev
git submodule update --init
cmake --workflow --preset release
```

This builds and tests everything. The programs are then in `build/release/apps/`. With `-DMAGARRAY_BUILD_APPS=OFF` only
the library and its tests are built, without Qt.

## Record

[pl-record](https://github.com/ArshiaS07/pl-record) stores every byte with the time at which it arrived. It decodes
nothing, so a mistake in a decoder can never cost a recording.

```
pl-record --device magarray --baud 921600 --dtr off --rts off \
    --port /dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0 \
    board.bsr
```

It ends with Ctrl-C. The port is the CP2102 adapter of the central board. What DTR and RTS do there is not known, and
all recordings so far were made with both off.

The line on the screen shows the rate. One board sends 19.6 kB/s. A few hundred bytes per second are only the noise of
an open line: the board has no power, or a wire is loose.

This adapter does not report damaged bytes, so the recorder has nothing to say about them, not even at a wrong baud
rate. `magarray-info` counts the messages with a wrong checksum.

If the recorder ends at once with `Input/output error`, the adapter does not answer the computer. Unplug it and plug it
in again, or run `usbreset 10c4:ea60` (package usbutils), which does the same.

## Look at a recording

```
magarray-view FILE.bsr                    plays it
magarray-view --follow FILE.bsr           stays at the end of a recording that is still being made
```

So to see the board live, run the recorder in one terminal and `magarray-view --follow board.bsr` in another.

The tiles show the sensors as they lie on the board, seen from the side of the chips:

| Key | Tiles | Answers |
|---|---|---|
| 1 | change of the field since the zero | where is the magnet, how far does it reach |
| 2 | field as read | what does the surrounding do |
| 3 | signal: change ÷ noise of one reading | which sensors see the magnet at all |
| 4 | noise on each axis, against the usual noise of the board | which sensor is worse than the others |
| 5 | peak: largest change since the zero | how far did the magnet reach on its way |

`Z` takes the last 2 s as the new zero, so press it while the magnet is far away. At first the zero is taken from
seconds 3 to 5.

The needle is the direction of the field. It reaches the circle when the field lies in the plane of the board, and is
short when the field stands on it. A full tip points toward the viewer, a hollow one away.

The numbers are means of the last 0.2 s, the curves show every reading. While the field changes fast, the two differ.

| Key | |
|---|---|
| Space | plays and stops |
| ← → | 1 s back and forth |
| Page Up, Page Down | 10 s back and forth |
| Home | to the beginning |
| End | to the end, and stays there while the file grows |
| T | all numbers as a table |
| R | turns the board by a quarter |
| D | light or dark |

`magarray-info` needs no window:

```
$ magarray-info FILE.bsr
...
board 0 on channel 1: 3199 scans in 40.0 s, judged in 8 parts

sensor  readings   noise at rest [uT]   largest
         per s       x     y     z       [uT]
     0     40.7    0.39  0.35  0.30     409.3   saturated in 4
     1     40.7    0.36  0.43  0.30     405.2   saturated in 2
     2     38.8    0.33  0.42  0.30     294.1
...
```

The scale is 8000 counts per gauss. In all programs, `--counts-per-gauss N` takes another one.

### Sensors that do not work

Both programs judge every sensor over 5 s, and call it

- **silent**: no new reading for half a second;
- **saturated**: a reading of 3.4 gauss (340 µT) or more. From there on the board's numbers have two meanings, and the
  window shows none;
- **stuck** or **noisy** on an axis: less than a quarter or more than 1.75 times the usual noise, which is the median of
  the sensors at rest.

Noise is only judged while the field does not change, and best in a recording at rest: a slowly moving magnet can make a
good sensor look noisy in some parts.

## Get the measurements

```
$ magarray-decode board.bsr > board.csv
started: 2026-12-07 15:22:30 UTC
scans: 60276
lost scans: 0
damaged messages: 0
rows: 751162
clipped: 0
repeated: 754751
torn: 987
```

The table goes to the file, and what is not in it to the screen. [docs/table.md](docs/table.md) describes both.

## Use the library

```cpp
#include <magarray/scans.hpp>
#include <pl_record.hpp>

auto file = pl::record::Reader::open("board.bsr");
if (!file) {
    std::println(stderr, "{}", file.error());
    return 1;
}
magarray::ScanDecoder decoder;
while (const auto chunk = file->next()) {
    for (const magarray::Scan& scan : decoder.decode(chunk->arrival, chunk->bytes)) {
        // scan.time, scan.readings[sensor][axis], scan.updated[sensor]
    }
}
// decoder.report() counts what was lost or damaged.
```

| Library | Task | Needs |
|---|---|---|
| `magarray::decoder` | bytes to messages (`frames.hpp`) to scans (`scans.hpp`) | the standard library, no files and no ports |
| `magarray::monitor` | how the sensors are doing | `decoder` |

With CMake: `add_subdirectory(magarray)` and link what is needed. Then the programs and the tests are not built, and
neither Qt nor the submodule is needed.

The library hands out counts, along each sensor's own axes, as the board sent them. It knows nothing about magnets,
calibration or positions.

## Documents

- [docs/protocol.md](docs/protocol.md): what the boards send, with its scale, range and noise, where the sensors are, and
  how each of these is known.
- [docs/table.md](docs/table.md): the columns that `magarray-decode` writes.
- [format.md of pl-record](https://github.com/ArshiaS07/pl-record/blob/main/docs/format.md): the layout of a recording.

## Develop

```
cmake --workflow --preset host            GCC with AddressSanitizer and UBSan, all tests
cmake --workflow --preset host-clang      the same with Clang
cmake --workflow --preset tidy            clang-tidy on every file
pre-commit run --all-files                formatting
```

A unit test lies beside its source, `scans.test.cpp` beside `scans.cpp`. `tests/captures` runs recordings of real boards
through the whole library.

## License

MIT, see [LICENSE](LICENSE).
