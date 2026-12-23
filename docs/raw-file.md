# The raw file (`.bsr`)

A recording of the serial line: every read of the port with the time its bytes arrived, and nothing decoded. A better
decoder can therefore be used on old recordings.

All numbers are little-endian.

| Bytes | Type | Content |
|---|---|---|
| 8 | text | `BSTREAM1`; the last character is the version of this layout |
| 8 | i64 | beginning of the recording on the PC's steady clock (`CLOCK_MONOTONIC`), ns |
| 8 | i64 | the same moment in UTC, ns since 1970 |
| 4 | u32 | length of the note |
| | text | the note: what the recorder knows about the recording, as a JSON object in UTF-8 |
| | | **then for every read, to the end of the file:** |
| 8 | i64 | when all bytes of this read were there, on the steady clock, ns |
| 4 | u32 | number of bytes |
| | bytes | what the read returned |

- An arrival time is never too early. It can be late: by a fraction of a millisecond as a rule, by more if the computer
  is busy.
- The arrival times and the beginning are on the same clock, so that recordings of several devices made on one computer
  without a restart fit together.
- Each read is written at once. A file that was cut off is good up to its last whole read, and a file that is still
  being written can be read and asked again later.
- A recording is always a new file. Nothing replaces or continues an old one.
- A read of more than 1 MiB is taken for damage: the line needs 11 s for so many bytes.
- The note names the device, the port, its baud rate and the recorder. The library passes it on as text.

`magarray/raw_file.hpp` has the reader and the writer of this layout, `RawFileReader` and `RawFileWriter`.
