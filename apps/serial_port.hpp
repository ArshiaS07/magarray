// The serial port of the boards. It only receives: nothing is ever sent to them.
#pragma once

#include <magarray/chunk.hpp>

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>

/// An open port. A thread of its own takes the bytes as they come and keeps up to kLargestChunk of
/// them, so the program may be busy for seconds.
class SerialPort {
public:
    /// 8 data bits, no parity, 1 stop bit. The error says why the port cannot be used.
    static std::expected<SerialPort, std::string> open(const std::string& path, std::uint32_t baud);

    SerialPort(SerialPort&&) noexcept;
    SerialPort& operator=(SerialPort&&) noexcept;
    ~SerialPort();

    /// What has arrived since the last call. Waits for it, for `patience` at most, and may return
    /// without any bytes. The error says that the port is lost.
    std::expected<magarray::Chunk, std::string> read(std::chrono::milliseconds patience);

    /// Whether bytes are missing, because the adapter or the computer was too slow.
    bool has_lost_bytes() const;

private:
    struct Connection;
    explicit SerialPort(std::unique_ptr<Connection> connection);

    std::unique_ptr<Connection> connection_;  // the thread knows its address
};
