#include "audio/vorbis.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

namespace shooter {

namespace {

struct Closer {
    void operator()(stb_vorbis* v) const { stb_vorbis_close(v); }
};

class VorbisStream : public MusicStream {
public:
    VorbisStream(std::shared_ptr<const std::vector<std::uint8_t>> file, std::unique_ptr<stb_vorbis, Closer> vorbis)
        : file_(std::move(file)), vorbis_(std::move(vorbis)), length_(stb_vorbis_stream_length_in_samples(vorbis_.get())) {}

    [[nodiscard]] std::uint64_t length() const override { return length_; }

    void seek(std::uint64_t frame) override {
        stb_vorbis_seek(vorbis_.get(), static_cast<unsigned>(std::min<std::uint64_t>(frame, length_)));
    }

    std::size_t read(std::span<float> out) override {
        std::size_t done = 0;
        while (done + 1 < out.size()) {
            const std::span<float> rest = out.subspan(done);
            const int got = stb_vorbis_get_samples_float_interleaved(vorbis_.get(), 2, rest.data(), static_cast<int>(rest.size()));
            if (got <= 0) {
                break;
            }
            done += static_cast<std::size_t>(got) * 2;
        }
        return done / 2;
    }

private:
    std::shared_ptr<const std::vector<std::uint8_t>> file_;  // what it reads from
    std::unique_ptr<stb_vorbis, Closer> vorbis_;
    std::uint64_t length_;
};

}  // namespace

std::unique_ptr<MusicStream> open_vorbis(std::shared_ptr<const std::vector<std::uint8_t>> file) {
    if (!file || file->empty() || file->size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return nullptr;
    }
    int error = 0;
    std::unique_ptr<stb_vorbis, Closer> vorbis(
        stb_vorbis_open_memory(file->data(), static_cast<int>(file->size()), &error, nullptr));
    if (!vorbis) {
        return nullptr;
    }
    const stb_vorbis_info info = stb_vorbis_get_info(vorbis.get());
    if (info.channels != 2 || info.sample_rate != static_cast<unsigned>(MusicPlayer::kRate) ||
        stb_vorbis_stream_length_in_samples(vorbis.get()) == 0) {
        return nullptr;
    }
    return std::make_unique<VorbisStream>(std::move(file), std::move(vorbis));
}

}  // namespace shooter
