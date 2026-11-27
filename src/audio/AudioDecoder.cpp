// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Audio.hpp>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <dr_flac.h>
#include <dr_wav.h>
#include <stdexcept>
#include <thread>
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

namespace mrr::audio {
namespace {
constexpr std::size_t codecBudget = 8 * 1024 * 1024;
struct Budget {
    std::atomic<std::size_t> used{};
};
struct alignas(std::max_align_t) Allocation {
    std::size_t bytes;
};
void *allocate(std::size_t size, void *user) {
    auto &budget = *static_cast<Budget *>(user);
    if (size > codecBudget - sizeof(Allocation))
        return nullptr;
    const auto total = size + sizeof(Allocation);
    const auto used = budget.used.load(std::memory_order_relaxed);
    if (total > codecBudget - used)
        return nullptr;
    auto *header = static_cast<Allocation *>(std::malloc(total));
    if (!header)
        return nullptr;
    header->bytes = total;
    budget.used.store(used + total, std::memory_order_relaxed);
    return header + 1;
}
void release(void *pointer, void *user) {
    if (!pointer)
        return;
    auto *header = static_cast<Allocation *>(pointer) - 1;
    static_cast<Budget *>(user)->used.fetch_sub(header->bytes, std::memory_order_relaxed);
    std::free(header);
}
void *reallocate(void *pointer, std::size_t size, void *user) {
    if (!pointer)
        return allocate(size, user);
    if (!size) {
        release(pointer, user);
        return nullptr;
    }
    if (size > codecBudget - sizeof(Allocation))
        return nullptr;
    auto &budget = *static_cast<Budget *>(user);
    auto *previous = static_cast<Allocation *>(pointer) - 1;
    const auto old = previous->bytes, total = size + sizeof(Allocation),
               used = budget.used.load(std::memory_order_relaxed);
    if (total > codecBudget - (used - old))
        return nullptr;
    auto *next = static_cast<Allocation *>(std::realloc(previous, total));
    if (!next)
        return nullptr;
    next->bytes = total;
    budget.used.store(used - old + total, std::memory_order_relaxed);
    return next + 1;
}
void demand(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}
float clean(float value) { return std::isfinite(value) ? std::clamp(value, -1.F, 1.F) : 0.F; }
std::array<float, 2> stereo(const float *source, unsigned channels) {
    if (channels == 1)
        return {clean(source[0]), clean(source[0])};
    float l = 0, r = 0;
    unsigned nl = 0, nr = 0;
    for (unsigned i = 0; i < channels; ++i) {
        if (i % 2) {
            r += clean(source[i]);
            ++nr;
        } else {
            l += clean(source[i]);
            ++nl;
        }
    }
    return {l / float(nl), r / float(nr)};
}
} // namespace
struct Decoder::Impl {
    Budget budget;
    std::vector<char> vorbisArena;
    Metadata info;
    drwav wav{};
    drflac *flac{};
    stb_vorbis *vorbis{};
    FILE *vorbisFile{};
    bool wavOpen{};
    ~Impl() {
        if (wavOpen)
            drwav_uninit(&wav);
        if (flac)
            drflac_close(flac);
        if (vorbis)
            stb_vorbis_close(vorbis);
        if (vorbisFile)
            std::fclose(vorbisFile);
    }
};
Decoder::Decoder(const std::filesystem::path &path) : impl_(std::make_unique<Impl>()) {
    demand(std::filesystem::is_regular_file(path) &&
               std::filesystem::file_size(path) <= 1024ULL * 1024 * 1024,
           "Audio asset missing or exceeds 1 GiB");
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    auto &d = *impl_;
    const drwav_allocation_callbacks wavAllocation{&d.budget, allocate, reallocate, release};
    const drflac_allocation_callbacks flacAllocation{&d.budget, allocate, reallocate, release};
    if (extension == ".wav") {
#ifdef _WIN32
        d.wavOpen = drwav_init_file_w(&d.wav, path.c_str(), &wavAllocation) != 0;
#else
        d.wavOpen = drwav_init_file(&d.wav, path.c_str(), &wavAllocation) != 0;
#endif
        demand(d.wavOpen, "Invalid WAV asset");
        d.info = {d.wav.sampleRate, d.wav.channels, d.wav.totalPCMFrameCount, "WAV"};
    } else if (extension == ".flac") {
#ifdef _WIN32
        d.flac = drflac_open_file_w(path.c_str(), &flacAllocation);
#else
        d.flac = drflac_open_file(path.c_str(), &flacAllocation);
#endif
        demand(d.flac != nullptr, "Invalid FLAC asset");
        d.info = {d.flac->sampleRate, d.flac->channels, d.flac->totalPCMFrameCount, "FLAC"};
    } else if (extension == ".ogg") {
        FILE *file{};
#ifdef _WIN32
        _wfopen_s(&file, path.c_str(), L"rb");
#else
        file = std::fopen(path.c_str(), "rb");
#endif
        demand(file != nullptr, "Cannot open Vorbis asset");
        d.vorbisFile = file;
        int error{};
        d.vorbisArena.resize(codecBudget);
        const stb_vorbis_alloc arena{d.vorbisArena.data(), int(d.vorbisArena.size())};
        d.vorbis = stb_vorbis_open_file(file, 0, &error, &arena);
        if (!d.vorbis) {
            throw std::runtime_error("Invalid Ogg Vorbis asset");
        }
        const auto info = stb_vorbis_get_info(d.vorbis);
        const auto length = stb_vorbis_stream_length_in_samples64(d.vorbis);
        demand(length > 0, "Invalid Vorbis duration");
        d.info = {info.sample_rate, unsigned(info.channels), std::uint64_t(length), "Vorbis"};
    } else
        throw std::runtime_error("Unsupported audio format: use WAV, FLAC or Ogg Vorbis");
    demand(d.info.rate >= 8000 && d.info.rate <= 192000 && d.info.channels >= 1 && d.info.channels <= 8 &&
               d.info.frames > 0 && d.info.frames <= std::uint64_t(d.info.rate) * 43200,
           "Unsupported audio metadata (8–192 kHz, 1–8 channels, maximum 12 hours)");
}
Decoder::~Decoder() = default;
const Metadata &Decoder::metadata() const { return impl_->info; }
std::size_t Decoder::workingBytes() const noexcept {
    return sizeof(Impl) + impl_->budget.used.load(std::memory_order_relaxed) + impl_->vorbisArena.size();
}
std::size_t Decoder::read(std::span<float> out) {
    auto &d = *impl_;
    const auto count = out.size() / d.info.channels;
    if (d.wavOpen)
        return std::size_t(drwav_read_pcm_frames_f32(&d.wav, count, out.data()));
    if (d.flac)
        return std::size_t(drflac_read_pcm_frames_f32(d.flac, count, out.data()));
    return std::size_t(stb_vorbis_get_samples_float_interleaved(
        d.vorbis, int(d.info.channels), out.data(), int(std::min<std::size_t>(out.size(), 0x7fffffff))));
}
bool Decoder::seek(std::uint64_t frame) {
    auto &d = *impl_;
    if (frame >= d.info.frames)
        return false;
    if (d.wavOpen)
        return drwav_seek_to_pcm_frame(&d.wav, frame) != 0;
    if (d.flac)
        return drflac_seek_to_pcm_frame(d.flac, frame) != 0;
    return frame <= 0xffffffffULL && stb_vorbis_seek(d.vorbis, unsigned(frame)) != 0;
}
std::shared_ptr<const Clip> decodeClip(const std::filesystem::path &path, std::size_t limit) {
    Decoder decoder(path);
    const auto info = decoder.metadata();
    const auto frames = (info.frames * outputRate + info.rate - 1) / info.rate;
    demand(limit <= 16 * 1024 * 1024 && frames <= limit / (2 * sizeof(float)),
           "SFX exceeds bounded resident cache; stream long assets");
    // Both source and destination allocations are bounded by the caller's cache limit.
    demand(info.frames <= limit / (info.channels * sizeof(float)),
           "Decoded source exceeds resident cache limit");
    std::vector<float> raw(std::size_t(info.frames) * info.channels);
    const auto readStart = std::chrono::steady_clock::now();
    demand(decoder.read(raw) == info.frames, "Truncated audio asset");
    const auto decodeCost =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - readStart).count();
    auto clip = std::make_shared<Clip>();
    clip->source = info;
    clip->stereo.resize(std::size_t(frames) * 2);
    const auto conversionStart = std::chrono::steady_clock::now();
    for (std::uint64_t i = 0; i < frames; ++i) {
        const auto position = i * info.rate;
        const auto a = std::min(position / outputRate, info.frames - 1), b = std::min(a + 1, info.frames - 1);
        const auto t = float(position % outputRate) / outputRate;
        auto l = stereo(raw.data() + a * info.channels, info.channels),
             r = stereo(raw.data() + b * info.channels, info.channels);
        for (unsigned c = 0; c < 2; ++c)
            clip->stereo[std::size_t(i) * 2 + c] = l[c] + (r[c] - l[c]) * t;
    }
    clip->decodeMilliseconds = decodeCost;
    clip->conversionMilliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - conversionStart).count();
    return clip;
}
struct Stream::Impl {
    Decoder decoder;
    std::unique_ptr<Decoder> intro;
    Metadata info;
    Loop loop;
    std::uint64_t start{};
    std::array<std::array<float, 2>, capacity> ring{};
    std::atomic<std::uint64_t> head{}, tail{};
    std::atomic<bool> done{}, error{};
    std::atomic<double> cost{};
    std::jthread worker;
    Impl(const std::filesystem::path &path, Loop l, std::uint64_t begin,
         const std::filesystem::path &introPath)
        : decoder(path), info(decoder.metadata()), loop(l), start(begin) {
        demand(begin < info.frames, "Audio start exceeds decoded frames");
        if (loop.repeats != 0) {
            if (!loop.end)
                loop.end = info.frames;
            demand(loop.begin < loop.end && loop.end <= info.frames && loop.repeats >= -1,
                   "Invalid source-sample loop boundaries");
        }
        if (!introPath.empty()) {
            intro = std::make_unique<Decoder>(introPath);
            demand(intro->metadata().rate == info.rate && intro->metadata().channels == info.channels,
                   "Separate intro/loop must have matching decoded sample rate and channels");
        }
        worker = std::jthread([this](std::stop_token stop) { produce(stop); });
        // Startup preroll is outside mixing; never wait on the consumer path.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
        while (head.load(std::memory_order_acquire) < 2048 && !done.load() &&
               std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    void produce(std::stop_token stop) noexcept {
        try {
            demand(decoder.seek(start), "Audio seek failed");
            std::array<float, 8192> raw{};
            std::size_t at{}, count{};
            bool inIntro = bool(intro);
            std::uint64_t source = inIntro ? 0 : start;
            int remaining = loop.repeats;
            Decoder *active = inIntro ? intro.get() : &decoder;
            auto next = [&](std::array<float, 2> &sample) {
                if (inIntro && source == intro->metadata().frames) {
                    inIntro = false;
                    active = &decoder;
                    source = loop.repeats != 0 ? loop.begin : start;
                    demand(decoder.seek(source), "Audio intro-loop transition seek failed");
                    at = count = 0;
                }
                if (!inIntro && loop.repeats != 0 && source == loop.end && remaining != 0) {
                    demand(decoder.seek(loop.begin), "Audio loop seek failed");
                    source = loop.begin;
                    at = count = 0;
                    if (remaining > 0)
                        --remaining;
                }
                if (source >= active->metadata().frames)
                    return false;
                if (at == count) {
                    const auto boundary =
                        (!inIntro && loop.repeats != 0 && remaining != 0 && source < loop.end)
                            ? loop.end
                            : active->metadata().frames;
                    const auto requested =
                        std::min<std::uint64_t>(raw.size() / info.channels, boundary - source);
                    count = active->read(std::span(raw).first(std::size_t(requested) * info.channels));
                    at = 0;
                    demand(count > 0, "Truncated audio stream");
                }
                sample = stereo(raw.data() + at * info.channels, info.channels);
                ++at;
                ++source;
                return true;
            };
            std::array<float, 2> a{}, b{};
            bool valid = next(a);
            bool hasNext = next(b);
            if (!hasNext)
                b = a;
            std::uint64_t phase = 0;
            while (valid && !stop.stop_requested()) {
                const auto h = head.load(std::memory_order_relaxed);
                if (h - tail.load(std::memory_order_acquire) >= capacity) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }
                const auto begin = std::chrono::steady_clock::now();
                const auto fraction = float(phase) / outputRate;
                ring[h % capacity] = {a[0] + (b[0] - a[0]) * fraction, a[1] + (b[1] - a[1]) * fraction};
                head.store(h + 1, std::memory_order_release);
                phase += info.rate;
                while (phase >= outputRate && valid) {
                    phase -= outputRate;
                    a = b;
                    if (!hasNext) {
                        valid = false;
                        break;
                    }
                    hasNext = next(b);
                    if (!hasNext)
                        b = a;
                }
                cost.fetch_add(
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin)
                        .count(),
                    std::memory_order_relaxed);
            }
        } catch (...) {
            error.store(true);
        }
        done.store(true, std::memory_order_release);
    }
};
Stream::Stream(const std::filesystem::path &path, Loop loop, std::uint64_t start,
               const std::filesystem::path &intro)
    : impl_(std::make_unique<Impl>(path, loop, start, intro)) {}
Stream::~Stream() = default;
bool Stream::pop(float &l, float &r) noexcept {
    auto &d = *impl_;
    const auto t = d.tail.load(std::memory_order_relaxed);
    if (t == d.head.load(std::memory_order_acquire))
        return false;
    const auto v = d.ring[t % capacity];
    l = v[0];
    r = v[1];
    d.tail.store(t + 1, std::memory_order_release);
    return true;
}
std::size_t Stream::buffered() const noexcept {
    const auto tail = impl_->tail.load(std::memory_order_acquire),
               head = impl_->head.load(std::memory_order_acquire);
    return std::min(capacity, std::size_t(head - tail));
}
bool Stream::ended() const noexcept { return impl_->done.load(std::memory_order_acquire) && !buffered(); }
bool Stream::failed() const noexcept { return impl_->error.load(); }
const Metadata &Stream::metadata() const { return impl_->info; }
double Stream::decodeMilliseconds() const noexcept { return impl_->cost.load(); }
std::size_t Stream::workingBytes() const noexcept {
    return sizeof(Impl) + impl_->decoder.workingBytes() + (impl_->intro ? impl_->intro->workingBytes() : 0);
}
} // namespace mrr::audio
