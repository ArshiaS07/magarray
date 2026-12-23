# magarray

Records what a board of 25 magnetometers sends (5 × 5 ST LIS3MDL, 80 scans per second): every byte, with the time it
arrived. Nothing is decoded, so a mistake in a decoder can never cost a recording.

## Build

Linux, a C++23 compiler (tested with GCC 15 and Clang 21), CMake 3.25, Ninja. On Ubuntu 26.04:

```
sudo apt install g++ cmake ninja-build libgtest-dev
git submodule update --init --recursive
cmake --workflow --preset release
```

This builds and tests everything. The program is then `build/release/apps/magarray-record`.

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

A thread waits for the bytes and wakes the program, which reads them and then takes the time. The board sends a scan
every 12.5 ms, so a recording shows by itself how much later each scan came than the earliest ones:

| | scans | mean | 99 % | largest |
|---|---|---|---|---|
| idle computer | 4799 | 0.52 ms | 1.04 ms | 1.31 ms |
| all processors busy | 1600 | 1.85 ms | 3.71 ms | 6.19 ms |

On an idle computer most of it comes from the USB adapter, which works in steps of 1 ms, the length of a USB frame:
without it, on a pseudo-terminal, the mean is 0.14 ms.

## Use the library

`magarray::raw_file` reads and writes recordings, see `magarray/raw_file.hpp`:

```cpp
#include <magarray/raw_file.hpp>

auto file = magarray::RawFileReader::open("board.bsr");
if (!file) {
    std::println(stderr, "{}", file.error());
    return 1;
}
while (const auto chunk = file->next()) {
    // chunk->arrival, chunk->bytes
}
```

With CMake: `add_subdirectory(magarray)` and link it. Then the programs and the tests are not built, and the submodules
are not needed. The layout of the files is in [docs/raw-file.md](docs/raw-file.md).

## Develop

```
cmake --workflow --preset host            GCC with AddressSanitizer and UBSan, all tests
cmake --workflow --preset host-clang      the same with Clang
cmake --workflow --preset tidy            clang-tidy on every file
pre-commit run --all-files                formatting
```

A unit test lies beside its source, `raw_file.test.cpp` beside `raw_file.cpp`. `tests/record` runs `magarray-record` on
a pseudo-terminal.

## License

MIT, see [LICENSE](LICENSE).
