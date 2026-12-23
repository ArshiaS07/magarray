#include <magarray/raw_file.hpp>

#include <magarray/little_endian.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <string_view>
#include <utility>

namespace magarray {
namespace {

constexpr std::string_view kMagic = "BSTREAM1";

/// False if the file ends first.
bool read(std::ifstream& file, std::span<char> bytes) {
    return file.read(bytes.data(), static_cast<std::streamsize>(bytes.size())).good();
}

/// Zero if the file ends first; the stream remembers that it did.
template <typename T>
T read_number(std::ifstream& file) {
    std::array<char, sizeof(T)> bytes{};
    read(file, bytes);
    return read_little_endian<T>(std::as_bytes(std::span(bytes)));
}

}  // namespace

RawFileReader::RawFileReader(std::ifstream file) : file_(std::move(file)) {
}

std::expected<RawFileReader, std::string> RawFileReader::open(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::unexpected(std::format("{} cannot be opened", path.string()));
    }
    std::array<char, kMagic.size()> magic{};
    if (!read(file, magic) || std::string_view(magic.data(), magic.size()) != kMagic) {
        return std::unexpected(std::format("{} is no recording of the board", path.string()));
    }

    RawFileReader reader(std::move(file));
    reader.started_ = Time(std::chrono::nanoseconds(read_number<std::int64_t>(reader.file_)));
    reader.started_at_ =
        WallTime(std::chrono::nanoseconds(read_number<std::int64_t>(reader.file_)));
    const auto note_size = read_number<std::uint32_t>(reader.file_);
    if (reader.file_) {
        reader.position_ = reader.file_.tellg();
        if (note_size <= reader.unread_bytes()) {
            reader.note_.resize(note_size);
            read(reader.file_, reader.note_);
            reader.position_ = reader.file_.tellg();
            return reader;
        }
    }
    return std::unexpected(std::format("{} ends inside its header", path.string()));
}

std::optional<Chunk> RawFileReader::next() {
    const Time arrival(std::chrono::nanoseconds(read_number<std::int64_t>(file_)));
    const auto size = read_number<std::uint32_t>(file_);
    if (file_ && size <= kLargestChunk) {
        Chunk chunk{.arrival = arrival, .bytes = std::vector<std::byte>(size)};
        // Bytes may be written through a pointer to char.
        const std::span bytes(reinterpret_cast<char*>(chunk.bytes.data()), size);
        if (read(file_, bytes)) {
            position_ += static_cast<std::streamoff>(sizeof(std::int64_t) + sizeof(size) + size);
            return chunk;
        }
    }
    file_.clear();
    file_.seekg(position_);
    return std::nullopt;
}

std::uint64_t RawFileReader::unread_bytes() {
    file_.seekg(0, std::ios::end);
    const std::streamoff size = file_.tellg();
    file_.seekg(position_);
    return static_cast<std::uint64_t>(size - position_);
}

}  // namespace magarray
