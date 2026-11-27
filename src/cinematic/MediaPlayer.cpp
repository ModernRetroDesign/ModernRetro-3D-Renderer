// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Media.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace mrr::media {
struct Player::Impl {
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::shared_ptr<const VideoFrame>> video;
    std::deque<AudioFrame> audio;
    std::shared_ptr<const VideoFrame> last;
    std::optional<Metadata> info;
    Statistics stats;
    std::atomic<bool> cancel{};
    double target{}, previousTarget{};
    bool paused{};
    std::uint64_t requested{}, handled{};
    std::jthread producer;
    explicit Impl(std::filesystem::path path, std::optional<FileIdentity> identity)
        : producer([this, path = std::move(path), identity](std::stop_token stop) {
              run(path, identity, stop);
          }) {}
    ~Impl() {
        cancel.store(true);
        producer.request_stop();
        changed.notify_all();
        if (producer.joinable())
            producer.join();
    }
    void counts() {
        stats.videoQueue = unsigned(video.size());
        stats.audioQueue = unsigned(audio.size());
        stats.queuedVideoBytes = 0;
        stats.queuedAudioBytes = 0;
        for (const auto &frame : video)
            stats.queuedVideoBytes += frame->image.rgba.size();
        if (last)
            stats.queuedVideoBytes += last->image.rgba.size();
        for (const auto &frame : audio)
            stats.queuedAudioBytes += frame.stereo.size() * sizeof(float);
    }
    void run(const std::filesystem::path &path, const std::optional<FileIdentity> &identity,
             std::stop_token stop) {
        try {
            auto unchanged = [&] {
                if (identity) {
                    const auto resolved = std::filesystem::canonical(path);
                    const auto local = resolved.lexically_relative(identity->root);
                    if (resolved != path || local.empty() || local.is_absolute() || *local.begin() == ".." ||
                        std::filesystem::file_size(path) != identity->bytes ||
                        std::filesystem::last_write_time(path) != identity->modified)
                        throw std::runtime_error(
                            "Replacement media changed or escaped its prepared root; reload profile");
                }
            };
            unchanged();
            Decoder decoder(path, &cancel);
            unchanged();
            {
                std::lock_guard lock(mutex);
                info = decoder.metadata();
                stats.ready = true;
                stats.diagnostic = "Software media decoder ready; emulator timeline remains authoritative";
            }
            while (!stop.stop_requested()) {
                std::uint64_t serial{};
                double desired{};
                bool seek{};
                {
                    std::unique_lock lock(mutex);
                    serial = requested;
                    desired = target;
                    seek = serial != handled;
                    while (!audio.empty() &&
                           double(audio.front().firstSample + std::int64_t(audio.front().stereo.size() / 2)) /
                                   48000 <
                               desired - .05)
                        audio.pop_front();
                    while (video.size() > 1 && video[1]->pts <= desired) {
                        video.pop_front();
                        ++stats.skipped;
                    }
                    counts();
                    if (!seek &&
                        (video.size() >= videoCapacity || audio.size() >= audioCapacity || stats.eof)) {
                        changed.wait_for(lock, std::chrono::milliseconds(3));
                        continue;
                    }
                }
                if (seek) {
                    if (!decoder.seek(std::clamp(desired, 0.0, decoder.metadata().duration)))
                        throw std::runtime_error("Replacement media seek failed");
                    std::lock_guard lock(mutex);
                    if (serial != requested)
                        continue;
                    handled = serial;
                    video.clear();
                    audio.clear();
                    last.reset();
                    stats.eof = false;
                    ++stats.seeks;
                    counts();
                }
                const auto begin = std::chrono::steady_clock::now();
                Decoded decoded;
                const bool more = decoder.next(decoded);
                const double elapsed =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin)
                        .count();
                std::lock_guard lock(mutex);
                stats.decodeMilliseconds += elapsed;
                stats.lastDecodeMilliseconds = elapsed;
                if (serial != requested)
                    continue;
                info = decoder.metadata();
                if (!more) {
                    stats.eof = true;
                    continue;
                }
                if (decoded.video) {
                    video.push_back(std::move(decoded.video));
                    ++stats.decoded;
                }
                if (decoded.audio && !decoded.audio->stereo.empty())
                    audio.push_back(std::move(*decoded.audio));
                counts();
            }
        } catch (const std::exception &error) {
            std::lock_guard lock(mutex);
            if (!cancel) {
                stats.failed = true;
                stats.diagnostic = error.what();
            }
            video.clear();
            audio.clear();
            last.reset();
            counts();
        }
    }
};
Player::Player(const std::filesystem::path &path, std::optional<FileIdentity> identity)
    : impl_(std::make_unique<Impl>(path, std::move(identity))) {}
Player::~Player() = default;
void Player::cancel() noexcept {
    impl_->cancel.store(true);
    impl_->producer.request_stop();
    impl_->changed.notify_all();
}
void Player::target(double seconds, bool paused) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 7200)
        throw std::runtime_error("Media target outside finite two-hour timeline");
    auto &d = *impl_;
    {
        std::lock_guard lock(d.mutex);
        if (seconds + .04 < d.previousTarget || seconds > d.previousTarget + .5) {
            ++d.requested;
            d.video.clear();
            d.audio.clear();
            d.last.reset();
            d.stats.eof = false;
        }
        d.previousTarget = d.target = seconds;
        d.paused = paused;
        d.stats.targetPts = seconds;
    }
    d.changed.notify_one();
}
void Player::seek(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 7200)
        throw std::runtime_error("Invalid media seek");
    auto &d = *impl_;
    {
        std::lock_guard lock(d.mutex);
        d.previousTarget = d.target = seconds;
        ++d.requested;
        d.video.clear();
        d.audio.clear();
        d.last.reset();
        d.stats.eof = false;
        d.counts();
    }
    d.changed.notify_one();
}
std::shared_ptr<const VideoFrame> Player::frame(double seconds) {
    auto &d = *impl_;
    std::unique_lock lock(d.mutex, std::try_to_lock);
    if (!lock)
        return {};
    bool selected{};
    while (!d.video.empty() && d.video.front()->pts <= seconds + .00001) {
        if (selected)
            ++d.stats.skipped;
        d.last = std::move(d.video.front());
        d.video.pop_front();
        selected = true;
    }
    if (selected)
        ++d.stats.framesPresented;
    d.counts();
    d.changed.notify_one();
    if (d.last) {
        d.stats.videoPts = d.last->pts;
        d.stats.driftSeconds = seconds - d.last->pts;
    }
    return d.last;
}
bool Player::audio(double seconds, std::span<float> out) {
    std::fill(out.begin(), out.end(), 0.F);
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 7200 || out.size() % 2)
        return false;
    auto &d = *impl_;
    std::unique_lock lock(d.mutex, std::try_to_lock);
    if (!lock)
        return false;
    const auto begin = std::int64_t(std::llround(seconds * 48000));
    auto cursor = begin;
    const auto end = begin + std::int64_t(out.size() / 2);
    for (const auto &block : d.audio) {
        const auto blockEnd = block.firstSample + std::int64_t(block.stereo.size() / 2);
        if (blockEnd <= cursor)
            continue;
        if (block.firstSample > cursor)
            break;
        const auto count = std::min(end, blockEnd) - cursor;
        std::copy_n(block.stereo.begin() + (cursor - block.firstSample) * 2, std::size_t(count) * 2,
                    out.begin() + (cursor - begin) * 2);
        cursor += count;
        if (cursor == end)
            break;
    }
    while (!d.audio.empty() &&
           d.audio.front().firstSample + std::int64_t(d.audio.front().stereo.size() / 2) <= end)
        d.audio.pop_front();
    d.counts();
    d.changed.notify_one();
    if (cursor != end) {
        ++d.stats.audioMissing;
        return false;
    }
    return true;
}
std::optional<Metadata> Player::metadata() const {
    std::lock_guard lock(impl_->mutex);
    return impl_->info;
}
Statistics Player::statistics() const {
    std::lock_guard lock(impl_->mutex);
    return impl_->stats;
}
} // namespace mrr::media
