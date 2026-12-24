# magarray

Records what a board of 25 magnetometers sends (5 × 5 ST LIS3MDL, 80 scans per second), and reads the recordings.

- `magarray-record` stores every byte with the time it arrived. It decodes nothing, so a mistake in a decoder can never
  cost a recording.
- `magarray-view` shows a recording in a window, also while it is being made.
- `magarray-info` tells in text what is in a recording and how each sensor did.
- The library turns the bytes into scans, for other programs.

![The window while a magnet comes down on the middle of the board](docs/magarray-view.png)

## Build

Linux, a C++23 compiler (tested with GCC 15 and Clang 21), CMake 3.25, Ninja. On Ubuntu 26.04:

```
sudo apt install g++ cmake ninja-build libgtest-dev libgmock-dev qt6-base-dev
git submodule update --init --recursive
cmake --workflow --preset release
```

This builds and tests everything. The programs are then in `build/release/apps/`. With `-DMAGARRAY_BUILD_APPS=OFF` only
the library is built, which needs neither Qt nor the submodules.

## Record

```
magarray-record FILE.bsr                  until Ctrl-C
magarray-record --seconds 60 FILE.bsr     for 60 s
```

The file is always a new one, and it is good at any moment: if the port is lost, the disk is full or the program is
killed, everything before that is there.

The line on the screen shows the rate. One board sends 19.6 kB/s. A few hundred bytes per second are only the noise of
an open line: the board has no power, or a wire is loose.

`--port PATH` takes another port than the CP2102 adapter of the central board.

If the recorder ends at once with `Input/output error`, the adapter does not answer the computer. Unplug it and plug it
in again, or run `usbreset 10c4:ea60` (package usbutils), which does the same.

### How late the arrival times are

A thread of its own waits for the bytes, reads them and takes the time right after that. What the program does
meanwhile, such as waiting for the disk, does not make a time late. On a pseudo-terminal in place of the adapter, with
the 80 messages per second that a board sends:

| | messages | mean | 99 % | largest |
|---|---|---|---|---|
| idle computer | 1600 | 0.25 ms | 0.35 ms | 2.2 ms |
| all processors busy | 3200 | 0.64 ms | 1.83 ms | 7.9 ms |

The USB adapter comes on top. It works in steps of 1 ms, the length of a USB frame.

## Look at a recording

```
magarray-view FILE.bsr                    plays it
magarray-view --follow FILE.bsr           stays at the end of a recording that is still being made
```

So to see the board live, run `magarray-record board.bsr` in one terminal and `magarray-view --follow board.bsr` in
another.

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

The scale is 8000 counts per gauss. In both programs, `--counts-per-gauss N` takes another one.

### Sensors that do not work

Both programs judge every sensor over 5 s, and call it

- **silent**: no new reading for half a second;
- **saturated**: a reading of 3.4 gauss (340 µT) or more. From there on the board's numbers have two meanings, and the
  window shows none;
- **stuck** or **noisy** on an axis: less than a quarter or more than 1.75 times the usual noise, which is the median of
  the sensors at rest.

Noise is only judged while the field does not change, and best in a recording at rest: a slowly moving magnet can make a
good sensor look noisy in some parts.

## Use the library

```cpp
#include <magarray/raw_file.hpp>
#include <magarray/scans.hpp>

auto file = magarray::RawFileReader::open("board.bsr");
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
| `magarray::raw_file` | reads and writes recordings of the serial line | |
| `magarray::monitor` | how the sensors are doing | `decoder` |

With CMake: `add_subdirectory(magarray)` and link what is needed. Then the programs and the tests are not built, and
neither Qt nor the submodules are needed.

The library hands out counts, along each sensor's own axes, as the board sent them. It knows nothing about magnets,
calibration or positions.

## Documents

- [docs/protocol.md](docs/protocol.md): what the boards send, with its scale, range and noise, where the sensors are, and
  how each of these is known.
- [docs/raw-file.md](docs/raw-file.md): the layout of a recording.

## Develop

```
cmake --workflow --preset host            GCC with AddressSanitizer and UBSan, all tests
cmake --workflow --preset host-clang      the same with Clang
cmake --workflow --preset tidy            clang-tidy on every file
pre-commit run --all-files                formatting
```

A unit test lies beside its source, `scans.test.cpp` beside `scans.cpp`. `tests/captures` runs recordings of real boards
through the whole library, and `tests/record` runs `magarray-record` on a pseudo-terminal.

## License

MIT, see [LICENSE](LICENSE).
