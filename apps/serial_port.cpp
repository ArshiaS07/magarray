#include "serial_port.hpp"

#include <pl_serial.h>
#include <pl_serial_posix.h>

#include <array>
#include <cstddef>
#include <format>
#include <semaphore>
#include <system_error>
#include <utility>
#include <vector>

using namespace magarray;

struct SerialPort::Connection {
    Connection() = default;
    ~Connection() {
        if (opened) {
            if (pl_serial_running(&port)) {
                pl_serial_stop(&port);
            }
            pl_serial_posix_close(&device);
        }
    }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    std::string error() const { return std::generic_category().message(device.error); }

    std::vector<std::uint8_t> received = std::vector<std::uint8_t>(kLargestChunk);
    std::array<std::uint8_t, 1> to_send{};  // never used, but the port wants a place for it
    std::counting_semaphore<> events{0};    // one for every call of the port
    pl_serial_posix_t device{};
    pl_serial_port_t port{};
    bool opened = false;
};

SerialPort::SerialPort(std::unique_ptr<Connection> connection)
    : connection_(std::move(connection)) {
}
SerialPort::SerialPort(SerialPort&&) noexcept = default;
SerialPort& SerialPort::operator=(SerialPort&&) noexcept = default;
SerialPort::~SerialPort() = default;

std::expected<SerialPort, std::string> SerialPort::open(const std::string& path,
                                                        std::uint32_t baud) {
    auto c = std::make_unique<Connection>();
    if (pl_serial_posix_open(&c->device, path.c_str()) != PL_SERIAL_OK) {
        return std::unexpected(std::format("{} cannot be opened: {}", path, c->error()));
    }
    const pl_serial_buffers_t buffers{.rx = c->received.data(),
                                      .rx_size = c->received.size(),
                                      .tx = c->to_send.data(),
                                      .tx_size = c->to_send.size()};
    pl_serial_init(&c->port, &pl_serial_posix, &c->device, &buffers);
    c->opened = true;

    // What DTR and RTS do on the central board is not known. All recordings so far were made with
    // both of them low. A port without these lines refuses, which is just as good.
    pl_serial_lines_set(&c->port, PL_SERIAL_LINE_DTR | PL_SERIAL_LINE_RTS, 0);
    pl_serial_callback_set(
        &c->port, PL_SERIAL_EVENT_RX | PL_SERIAL_EVENT_FAULT,
        [](void* events, std::uint32_t) {
            static_cast<std::counting_semaphore<>*>(events)->release();
        },
        &c->events);

    const pl_serial_config_t config{.baud = baud,
                                    .data_bits = 8,
                                    .parity = PL_SERIAL_PARITY_NONE,
                                    .stop_bits = PL_SERIAL_STOP_BITS_1,
                                    .flow_tx = PL_SERIAL_FLOW_NONE,
                                    .flow_rx = PL_SERIAL_FLOW_NONE};
    if (pl_serial_configure(&c->port, &config) != PL_SERIAL_OK ||
        pl_serial_start(&c->port) != PL_SERIAL_OK) {
        return std::unexpected(std::format("{} does not work at {} baud", path, baud));
    }
    return SerialPort(std::move(c));
}

std::expected<Chunk, std::string> SerialPort::read(std::chrono::milliseconds patience) {
    pl_serial_port_t& port = connection_->port;
    static_cast<void>(connection_->events.try_acquire_for(patience));
    Chunk chunk{.arrival = {}, .bytes = std::vector<std::byte>(pl_serial_rx_count(&port))};
    pl_serial_read(&port, chunk.bytes.data(), chunk.bytes.size());
    // Not taken earlier, in the callback: it cannot know which bytes are there by now, and no byte
    // may get a time before its arrival.
    chunk.arrival = std::chrono::steady_clock::now();
    if (chunk.bytes.empty() && pl_serial_fault(&port) != PL_SERIAL_OK) {
        return std::unexpected(std::format("the port is lost: {}", connection_->error()));
    }
    return chunk;
}

bool SerialPort::has_lost_bytes() const {
    pl_serial_stats_t stats;
    pl_serial_stats(&connection_->port, &stats);
    return stats.count[PL_SERIAL_COUNT_OVERRUN] != 0 || stats.count[PL_SERIAL_COUNT_RX_FULL] != 0;
}
