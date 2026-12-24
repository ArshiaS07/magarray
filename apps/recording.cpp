#include "recording.hpp"

#include <utility>

Recording::Recording(pl::record::Reader file) : file_(std::move(file)) {
    update();
}

std::expected<Recording, std::string> Recording::open(const std::filesystem::path& path) {
    return pl::record::Reader::open(path).transform(
        [](pl::record::Reader&& file) { return Recording(std::move(file)); });
}

bool Recording::update() {
    bool something = false;
    while (const auto chunk = file_.next()) {
        something = true;
        for (const magarray::Scan& scan : decoder_.decode(chunk->arrival, chunk->bytes)) {
            boards_[scan.board].push_back(scan);
        }
    }
    return something;
}
