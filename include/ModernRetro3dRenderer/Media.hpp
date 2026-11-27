// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <atomic>
#include <filesystem>

namespace mrr::media {
struct Metadata {
    unsigned width{}, height{};
    double duration{}, frameRate{}, startTime{};
    float sampleAspect = 1;
    bool audio{};
    unsigned audioRate{}, audioChannels{};
    std::string container, videoCodec, audioCodec, pixelFormat, color, fallback;
};
struct VideoFrame {
    RgbaImage image;
    double pts{}, duration{};
    float sampleAspect = 1;
};
struct AudioFrame {
    std::vector<float> stereo;
    std::int64_t firstSample{};
};
struct FileIdentity {
    std::filesystem::path root;
    std::uintmax_t bytes{};
    std::filesystem::file_time_type modified;
};
struct Decoded {
    std::shared_ptr<const VideoFrame> video;
    std::optional<AudioFrame> audio;
};
struct Statistics {
    unsigned videoQueue{}, audioQueue{};
    std::size_t queuedVideoBytes{}, queuedAudioBytes{};
    std::uint64_t decoded{}, skipped{}, seeks{}, audioMissing{}, framesPresented{};
    double decodeMilliseconds{}, lastDecodeMilliseconds{}, videoPts{}, targetPts{}, driftSeconds{};
    bool ready{}, eof{}, failed{};
    std::string diagnostic;
};
bool available() noexcept;
std::string configuration();
// All operations on this synchronous decoder belong to one producer/loader thread.
class Decoder {
  public:
    explicit Decoder(const std::filesystem::path &, const std::atomic<bool> *cancel = nullptr);
    ~Decoder();
    const Metadata &metadata() const;
    bool next(Decoded &);
    bool seek(double seconds);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
// Bounded local file producer. Disk/codec work never holds the consumer mutex.
class Player {
  public:
    static constexpr unsigned videoCapacity = 4, audioCapacity = 64;
    explicit Player(const std::filesystem::path &, std::optional<FileIdentity> = {});
    ~Player();
    void cancel() noexcept;
    void target(double seconds, bool paused = false);
    void seek(double seconds);
    std::shared_ptr<const VideoFrame> frame(double seconds);
    bool audio(double seconds, std::span<float> stereo);
    std::optional<Metadata> metadata() const;
    Statistics statistics() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace mrr::media
