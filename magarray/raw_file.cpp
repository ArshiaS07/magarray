#include <magarray/raw_file.hpp>

#include <magarray/little_endian.hpp>

#include <array>
#include <cerrno>
#include <cstddef>
#include <format>
#include <span>
#include <string_view>
#include <system_error>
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

void append(std::ofstream& file, std::span<const std::byte> bytes) {
    // Bytes may be read through a pointer to char.
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}

/// Why the last operation on a file failed.
std::string reason() {
    return std::generic_category().message(errno);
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

RawFileWriter::RawFileWriter(std::ofstream file) : file_(std::move(file)) {
}

std::expected<RawFileWriter, std::string> RawFileWriter::create(const std::filesystem::path& path,
                                                                std::string_view note) {
    std::ofstream file(path, std::ios::binary | std::ios::noreplace);
    const Time started = std::chrono::steady_clock::now();
    const WallTime started_at = std::chrono::system_clock::now();
    if (file) {
        append(file, std::as_bytes(std::span(kMagic)));
        append(file, to_little_endian(std::int64_t{started.time_since_epoch().count()}));
        append(file, to_little_endian(std::int64_t{started_at.time_since_epoch().count()}));
        append(file, to_little_endian(static_cast<std::uint32_t>(note.size())));
        append(file, std::as_bytes(std::span(note)));
        file.flush();
    }
    if (!file) {
        return std::unexpected(std::format("{} cannot be created: {}", path.string(), reason()));
    }
    return RawFileWriter(std::move(file));
}

std::expected<void, std::string> RawFileWriter::write(const Chunk& chunk) {
    const std::int64_t arrival = chunk.arrival.time_since_epoch().count();
    append(file_, to_little_endian(arrival));
    append(file_, to_little_endian(static_cast<std::uint32_t>(chunk.bytes.size())));
    append(file_, chunk.bytes);
    if (!file_.flush()) {
        return std::unexpected(std::format("the file cannot grow: {}", reason()));
    }
    return {};
}

}  // namespace magarray
