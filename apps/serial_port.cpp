#include "serial_port.hpp"

#include <pl_serial.h>
#include <pl_serial_posix.h>

#include <array>
#include <condition_variable>
#include <cstddef>
#include <format>
#include <mutex>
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

    bool is_lost() const { return pl_serial_fault(&port) != PL_SERIAL_OK; }
    std::string error() const { return std::generic_category().message(device.error); }

    /// The port's thread calls this when bytes have arrived and when the port is lost.
    void take_bytes() {
        Chunk chunk{.arrival = {}, .bytes = std::vector<std::byte>(pl_serial_rx_count(&port))};
        pl_serial_read(&port, chunk.bytes.data(), chunk.bytes.size());
        // After the read, so that no byte gets a time before its arrival.
        chunk.arrival = std::chrono::steady_clock::now();
        {
            const std::scoped_lock lock(mutex);
            if (!chunk.bytes.empty()) {
                arrived.push_back(std::move(chunk));
            }
        }
        news.notify_one();
    }

    std::vector<std::uint8_t> received = std::vector<std::uint8_t>(kLargestChunk);
    std::array<std::uint8_t, 1> to_send{};  // never used, but the port wants a place for it
    pl_serial_posix_t device{};
    pl_serial_port_t port{};
    bool opened = false;

    std::mutex mutex;              // for `arrived`, which two threads use
    std::condition_variable news;  // bytes have arrived, or the port is lost
    std::vector<Chunk> arrived;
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
        [](void* connection, std::uint32_t) noexcept {
            static_cast<Connection*>(connection)->take_bytes();
        },
        c.get());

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

std::expected<std::vector<Chunk>, std::string>
SerialPort::read(std::chrono::milliseconds patience) {
    Connection& c = *connection_;
    std::unique_lock lock(c.mutex);
    c.news.wait_for(lock, patience, [&] { return !c.arrived.empty() || c.is_lost(); });
    if (c.arrived.empty() && c.is_lost()) {
        return std::unexpected(std::format("the port is lost: {}", c.error()));
    }
    return std::exchange(c.arrived, {});
}

bool SerialPort::has_lost_bytes() const {
    pl_serial_stats_t stats;
    pl_serial_stats(&connection_->port, &stats);
    return stats.count[PL_SERIAL_COUNT_OVERRUN] != 0;
}
