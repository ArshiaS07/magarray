#include <magarray/frames.hpp>

#include <magarray/little_endian.hpp>

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>

namespace magarray {
namespace {

constexpr std::array kEnvelopeSync{std::byte{0xAD}, std::byte{0x69}};
constexpr std::array kFrameSync{std::byte{0xFA}, std::byte{0x70}};
constexpr std::uint8_t kEnvelopeType = 0xAA;

/// The layout that envelope and frame share:
///
///     sync (2 bytes) | type | number | length (2) | payload | sum (2)
class Message {
public:
    static constexpr std::size_t kHeaderSize = 6;
    static constexpr std::size_t kSumSize = 2;

    /// `bytes` begin with the message, may go on after it, and have at least its header.
    explicit Message(std::span<const std::byte> bytes) : bytes_(bytes) {}

    bool has_sync(std::span<const std::byte, 2> sync) const {
        return std::ranges::equal(bytes_.first<2>(), sync);
    }
    std::uint8_t type() const { return std::to_integer<std::uint8_t>(bytes_[2]); }
    std::uint8_t number() const { return std::to_integer<std::uint8_t>(bytes_[3]); }
    std::size_t length() const { return read_little_endian<std::uint16_t>(bytes_.subspan(4)); }
    std::size_t size() const { return kHeaderSize + length() + kSumSize; }

    // These two need the whole message.
    std::span<const std::byte> payload() const { return bytes_.subspan(kHeaderSize, length()); }
    bool sum_is_right() const {
        // It covers everything between the sync and itself.
        const auto covered = bytes_.subspan(2, size() - 2 - kSumSize);
        const auto add = [](std::uint32_t sum, std::byte b) {
            return sum + std::to_integer<std::uint32_t>(b);
        };
        return std::ranges::fold_left(covered, std::uint32_t{0}, add) % 65536 ==
               read_little_endian<std::uint16_t>(bytes_.subspan(size() - kSumSize));
    }

private:
    std::span<const std::byte> bytes_;
};

// A sync can also occur inside a payload. Without this limit the parser would then wait for up to
// 64 KiB, and hold back every frame in them.
constexpr std::size_t kLongestFrame = Message::kHeaderSize + kLongestPayload + Message::kSumSize;

/// Nothing if the envelope holds something else.
std::optional<Frame> frame_in(const Message& envelope) {
    const std::span<const std::byte> inside = envelope.payload();
    if (inside.size() < Message::kHeaderSize) {
        return std::nullopt;
    }
    const Message frame(inside);
    if (!frame.has_sync(kFrameSync) || frame.size() != inside.size() || !frame.sum_is_right()) {
        return std::nullopt;
    }
    return Frame{.type = frame.type(),
                 .board = frame.number(),
                 .channel = envelope.number(),
                 .payload = frame.payload()};
}

}  // namespace

std::vector<Frame> FrameParser::parse(std::span<const std::byte> bytes) {
    buffer_.erase(buffer_.begin(), buffer_.begin() + used_);
    buffer_.append_range(bytes);

    std::vector<Frame> frames;
    std::span<const std::byte> rest = buffer_;
    const auto skip_byte = [&] {
        rest = rest.subspan(1);
        ++errors_.skipped_bytes;
    };
    while (rest.size() >= Message::kHeaderSize) {
        const Message envelope(rest);
        if (!envelope.has_sync(kEnvelopeSync) || envelope.type() != kEnvelopeType ||
            envelope.length() > kLongestFrame) {
            skip_byte();
        } else if (envelope.size() > rest.size()) {
            break;
        } else if (!envelope.sum_is_right()) {
            // This may have been a sync by chance, with a whole envelope behind it. So the search
            // goes on from the next byte and not after these.
            ++errors_.checksum;
            skip_byte();
        } else {
            rest = rest.subspan(envelope.size());
            if (const auto frame = frame_in(envelope)) {
                frames.push_back(*frame);
            } else {
                ++errors_.malformed;
            }
        }
    }
    used_ = std::ssize(buffer_) - std::ssize(rest);
    return frames;
}

}  // namespace magarray
