// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Media.hpp>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>
#ifdef MRR_HAS_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#endif

namespace mrr::media {
namespace {
void demand(bool value, std::string_view why) {
    if (!value)
        throw std::runtime_error(std::string(why));
}
#ifdef MRR_HAS_FFMPEG
void check(int result, std::string_view why) {
    if (result < 0) {
        char text[AV_ERROR_MAX_STRING_SIZE]{};
        av_strerror(result, text, sizeof(text));
        throw std::runtime_error(std::string(why) + ": " + text);
    }
}
bool finiteRange(double n, double maximum) { return std::isfinite(n) && n >= 0 && n <= maximum; }
#endif
} // namespace
bool available() noexcept {
#ifdef MRR_HAS_FFMPEG
    return true;
#else
    return false;
#endif
}
std::string configuration() {
#ifdef MRR_HAS_FFMPEG
    return std::string(av_version_info()) + " | " + avcodec_license() + " | " + avcodec_configuration();
#else
    return "Video decoder unavailable: configure the audited optional FFmpeg SDK";
#endif
}
struct Decoder::Impl {
    Metadata metadata;
#ifdef MRR_HAS_FFMPEG
    AVFormatContext *format{};
    AVCodecContext *video{}, *audio{};
    AVPacket *packet{};
    AVFrame *frame{};
    SwsContext *scale{};
    SwrContext *resample{};
    AVPixelFormat scaleFormat = AV_PIX_FMT_NONE;
    unsigned scaleWidth{}, scaleHeight{};
    int videoIndex = -1, audioIndex = -1;
    bool receiveVideo{}, receiveAudio{}, flushed{};
    std::optional<std::int64_t> audioNext;
    int resampleRate{}, resampleFormat{}, resampleChannels{};
    const std::atomic<bool> *cancel{};
    ~Impl() {
        swr_free(&resample);
        sws_freeContext(scale);
        av_frame_free(&frame);
        av_packet_free(&packet);
        avcodec_free_context(&audio);
        avcodec_free_context(&video);
        avformat_close_input(&format);
    }
    static int interrupt(void *opaque) {
        auto *self = static_cast<Impl *>(opaque);
        return self->cancel && self->cancel->load(std::memory_order_relaxed);
    }
    AVCodecContext *open(int index) {
        auto *parameters = format->streams[index]->codecpar;
        const auto *codec = avcodec_find_decoder(parameters->codec_id);
        demand(codec, "Unsupported media codec");
        auto *context = avcodec_alloc_context3(codec);
        demand(context, "Media codec allocation failed");
        try {
            check(avcodec_parameters_to_context(context, parameters), "Media codec parameters");
            context->thread_count = 2;
            context->max_pixels = 3840LL * 2160;
            context->err_recognition = AV_EF_CAREFUL | AV_EF_EXPLODE;
            check(avcodec_open2(context, codec, nullptr), "Open media codec");
        } catch (...) {
            avcodec_free_context(&context);
            throw;
        }
        return context;
    }
    double pts(int index) const {
        demand(frame->best_effort_timestamp != AV_NOPTS_VALUE, "Media frame has no presentation timestamp");
        const auto result =
            frame->best_effort_timestamp * av_q2d(format->streams[index]->time_base) - metadata.startTime;
        demand(std::isfinite(result) && result >= -10 && result <= 7210, "Media timestamp exceeds bounds");
        return result;
    }
    std::shared_ptr<const VideoFrame> convertVideo() {
        demand(frame->width > 0 && frame->height > 0 && frame->width <= 3840 && frame->height <= 2160,
               "Video resolution exceeds 3840x2160 bound");
        const auto transfer = frame->color_trc;
        const auto primaries = frame->color_primaries;
        demand(transfer != AVCOL_TRC_SMPTE2084 && transfer != AVCOL_TRC_ARIB_STD_B67,
               "HDR PQ/HLG output unsupported; retain original");
        demand(primaries == AVCOL_PRI_UNSPECIFIED || primaries == AVCOL_PRI_BT709,
               "Unsupported video primaries; retain original");
        demand(transfer == AVCOL_TRC_UNSPECIFIED || transfer == AVCOL_TRC_BT709 ||
                   transfer == AVCOL_TRC_SMPTE170M || transfer == AVCOL_TRC_IEC61966_2_1 ||
                   transfer == AVCOL_TRC_LINEAR || transfer == AVCOL_TRC_GAMMA22 ||
                   transfer == AVCOL_TRC_GAMMA28,
               "Unsupported SDR transfer function");
        const auto matrix = frame->colorspace;
        int colorspace{};
        if (matrix == AVCOL_SPC_BT709)
            colorspace = SWS_CS_ITU709;
        else if (matrix == AVCOL_SPC_BT470BG || matrix == AVCOL_SPC_SMPTE170M)
            colorspace = SWS_CS_ITU601;
        else if (matrix == AVCOL_SPC_UNSPECIFIED)
            colorspace = frame->height >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601;
        else
            throw std::runtime_error("Unsupported video matrix coefficients");
        if (!scale || scaleWidth != unsigned(frame->width) || scaleHeight != unsigned(frame->height) ||
            scaleFormat != frame->format) {
            sws_freeContext(scale);
            scale = sws_getContext(frame->width, frame->height, AVPixelFormat(frame->format), frame->width,
                                   frame->height, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
            demand(scale, "Video color conversion unavailable");
            scaleWidth = unsigned(frame->width);
            scaleHeight = unsigned(frame->height);
            scaleFormat = AVPixelFormat(frame->format);
        }
        const auto *coefficients = sws_getCoefficients(colorspace);
        check(sws_setColorspaceDetails(scale, coefficients, frame->color_range == AVCOL_RANGE_JPEG,
                                       coefficients, 1, 0, 1 << 16, 1 << 16),
              "Video matrix/range conversion");
        auto result = std::make_shared<VideoFrame>();
        result->image.width = unsigned(frame->width);
        result->image.height = unsigned(frame->height);
        result->image.rgba.resize(std::size_t(frame->width) * frame->height * 4);
        std::uint8_t *destination[4]{result->image.rgba.data(), nullptr, nullptr, nullptr};
        int stride[4]{frame->width * 4, 0, 0, 0};
        demand(sws_scale(scale, frame->data, frame->linesize, 0, frame->height, destination, stride) ==
                   frame->height,
               "Incomplete video color conversion");
        if (transfer != AVCOL_TRC_IEC61966_2_1) {
            std::array<std::uint8_t, 256> lut{};
            for (unsigned i = 0; i < 256; ++i) {
                double value = i / 255.0, linear{};
                if (transfer == AVCOL_TRC_LINEAR)
                    linear = value;
                else if (transfer == AVCOL_TRC_GAMMA22)
                    linear = std::pow(value, 2.2);
                else if (transfer == AVCOL_TRC_GAMMA28)
                    linear = std::pow(value, 2.8);
                else
                    linear = value < .081 ? value / 4.5 : std::pow((value + .099) / 1.099, 1 / .45);
                const double srgb =
                    linear <= .0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1 / 2.4) - .055;
                lut[i] = std::uint8_t(std::clamp(std::lround(srgb * 255), 0L, 255L));
            }
            for (std::size_t i = 0; i < result->image.rgba.size(); i += 4)
                for (unsigned c = 0; c < 3; ++c)
                    result->image.rgba[i + c] = lut[result->image.rgba[i + c]];
        }
        result->pts = pts(videoIndex);
        result->duration = frame->duration > 0
                               ? frame->duration * av_q2d(format->streams[videoIndex]->time_base)
                               : 1 / metadata.frameRate;
        auto sar = frame->sample_aspect_ratio.num > 0 ? frame->sample_aspect_ratio
                                                      : format->streams[videoIndex]->sample_aspect_ratio;
        result->sampleAspect = sar.num > 0 && sar.den > 0 ? float(av_q2d(sar)) : 1;
        demand(result->sampleAspect > 0 && result->sampleAspect <= 16, "Unsupported sample aspect ratio");
        metadata.pixelFormat = av_get_pix_fmt_name(AVPixelFormat(frame->format));
        metadata.color = "matrix=" + std::to_string(matrix) +
                         ", range=" + std::to_string(frame->color_range) +
                         ", primaries=" + std::to_string(primaries) +
                         ", transfer=" + std::to_string(transfer) + "; output sRGB RGBA8";
        if (matrix == AVCOL_SPC_UNSPECIFIED || transfer == AVCOL_TRC_UNSPECIFIED ||
            primaries == AVCOL_PRI_UNSPECIFIED)
            metadata.fallback = "Missing SDR metadata: SD BT601/HD BT709 matrix, BT709 primaries/transfer, "
                                "limited range unless explicitly full";
        return result;
    }
    AudioFrame convertAudio() {
        demand(frame->sample_rate >= 8000 && frame->sample_rate <= 192000 &&
                   frame->ch_layout.nb_channels >= 1 && frame->ch_layout.nb_channels <= 8 &&
                   frame->nb_samples > 0 && frame->nb_samples <= 16384,
               "Audio frame exceeds media bounds");
        if (!resample) {
            resampleRate = frame->sample_rate;
            resampleFormat = frame->format;
            resampleChannels = frame->ch_layout.nb_channels;
            AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
            check(swr_alloc_set_opts2(&resample, &stereo, AV_SAMPLE_FMT_FLT, 48000, &frame->ch_layout,
                                      AVSampleFormat(frame->format), frame->sample_rate, 0, nullptr),
                  "Media resampler allocation");
            check(swr_init(resample), "Media resampler initialization");
        }
        demand(frame->sample_rate == resampleRate && frame->format == resampleFormat &&
                   frame->ch_layout.nb_channels == resampleChannels,
               "Midstream audio format change unsupported");
        const double time =
            pts(audioIndex) - double(swr_get_delay(resample, frame->sample_rate)) / frame->sample_rate;
        const auto first = std::int64_t(std::llround(time * 48000));
        if (!audioNext || std::abs(first - *audioNext) > 2400)
            audioNext = first;
        const int capacity =
            int(av_rescale_rnd(swr_get_delay(resample, frame->sample_rate) + frame->nb_samples, 48000,
                               frame->sample_rate, AV_ROUND_UP));
        demand(capacity > 0 && capacity <= 32768, "Media audio conversion bound");
        AudioFrame result;
        result.firstSample = *audioNext;
        result.stereo.resize(std::size_t(capacity) * 2);
        auto *data = reinterpret_cast<std::uint8_t *>(result.stereo.data());
        const auto count =
            swr_convert(resample, &data, capacity, const_cast<const std::uint8_t **>(frame->extended_data),
                        frame->nb_samples);
        check(count, "Media audio conversion");
        result.stereo.resize(std::size_t(count) * 2);
        *audioNext += count;
        for (auto &value : result.stereo) {
            demand(std::isfinite(value), "Nonfinite media audio");
            value = std::clamp(value, -1.F, 1.F);
        }
        return result;
    }
#endif
};
Decoder::Decoder(const std::filesystem::path &path, const std::atomic<bool> *cancel)
    : impl_(std::make_unique<Impl>()) {
#ifdef MRR_HAS_FFMPEG
    static std::once_flag once;
    std::call_once(once, [] {
        // Reject a wrongly supplied SDK before opening media. The pinned build
        // disables networking and exposes only the local file protocol.
        for (const int output : {0, 1}) {
            void *opaque = nullptr;
            while (const char *protocol = avio_enum_protocols(&opaque, output))
                demand(std::string_view(protocol) == "file", "Media SDK exposes a nonlocal protocol");
        }
        av_max_alloc(64 * 1024 * 1024);
    });
    const auto bytes = std::filesystem::file_size(path);
    demand(bytes > 0 && bytes <= 1024ULL * 1024 * 1024, "Media file must be nonempty and at most 1 GiB");
    const auto extension = path.extension().string();
    demand(extension == ".webm" || extension == ".mkv",
           "Only audited Matroska/WebM containers are supported");
    auto &d = *impl_;
    d.cancel = cancel;
    d.format = avformat_alloc_context();
    demand(d.format, "Media format allocation failed");
    d.format->interrupt_callback = {Impl::interrupt, &d};
    d.format->max_streams = 4;
    d.format->probesize = 1024 * 1024;
    d.format->max_analyze_duration = 5 * AV_TIME_BASE;
    AVDictionary *options{};
    av_dict_set(&options, "protocol_whitelist", "file", 0);
    const auto utf8 = path.u8string();
    const int opened = avformat_open_input(&d.format, reinterpret_cast<const char *>(utf8.c_str()),
                                           av_find_input_format("matroska"), &options);
    av_dict_free(&options);
    check(opened, "Open local replacement video");
    check(avformat_find_stream_info(d.format, nullptr), "Read replacement media metadata");
    unsigned videos{}, audios{};
    for (unsigned i = 0; i < d.format->nb_streams; ++i) {
        const auto *p = d.format->streams[i]->codecpar;
        if (p->codec_type == AVMEDIA_TYPE_VIDEO) {
            ++videos;
            d.videoIndex = int(i);
            demand(p->codec_id == AV_CODEC_ID_VP8 || p->codec_id == AV_CODEC_ID_VP9,
                   "Only software VP8/VP9 video is enabled");
            demand(p->width > 0 && p->height > 0 && p->width <= 3840 && p->height <= 2160,
                   "Video metadata exceeds resolution bound");
        }
        if (p->codec_type == AVMEDIA_TYPE_AUDIO) {
            ++audios;
            d.audioIndex = int(i);
            demand(p->codec_id == AV_CODEC_ID_VORBIS || p->codec_id == AV_CODEC_ID_FLAC ||
                       p->codec_id == AV_CODEC_ID_PCM_S16LE,
                   "Unsupported embedded media audio codec");
            demand(p->sample_rate >= 8000 && p->sample_rate <= 192000 && p->ch_layout.nb_channels >= 1 &&
                       p->ch_layout.nb_channels <= 8,
                   "Unsupported embedded audio metadata");
        }
    }
    demand(videos == 1 && audios <= 1, "Media requires one video and at most one audio track");
    d.video = d.open(d.videoIndex);
    if (d.audioIndex >= 0)
        d.audio = d.open(d.audioIndex);
    d.packet = av_packet_alloc();
    d.frame = av_frame_alloc();
    demand(d.packet && d.frame, "Media packet/frame allocation failed");
    auto &m = d.metadata;
    m.width = unsigned(d.video->width);
    m.height = unsigned(d.video->height);
    m.audio = d.audio != nullptr;
    m.audioRate = d.audio ? unsigned(d.audio->sample_rate) : 0;
    m.audioChannels = d.audio ? unsigned(d.audio->ch_layout.nb_channels) : 0;
    demand(d.format->duration != AV_NOPTS_VALUE, "Unknown media duration unsupported");
    m.duration = double(d.format->duration) / AV_TIME_BASE;
    demand(finiteRange(m.duration, 7200) && m.duration > 0, "Media duration exceeds two-hour bound");
    const auto *stream = d.format->streams[d.videoIndex];
    m.startTime = stream->start_time != AV_NOPTS_VALUE ? stream->start_time * av_q2d(stream->time_base) : 0;
    const auto fps = av_guess_frame_rate(d.format, const_cast<AVStream *>(stream), nullptr);
    m.frameRate = fps.num && fps.den ? av_q2d(fps) : 30;
    demand(m.frameRate >= 1 && m.frameRate <= 120, "Media frame rate outside 1..120");
    m.sampleAspect = stream->sample_aspect_ratio.num > 0 ? float(av_q2d(stream->sample_aspect_ratio)) : 1;
    m.container = "Matroska/WebM";
    m.videoCodec = avcodec_get_name(d.video->codec_id);
    m.audioCodec = d.audio ? avcodec_get_name(d.audio->codec_id) : "none";
    demand(av_dict_get(stream->metadata, "alpha_mode", nullptr, 0) == nullptr,
           "Alpha video unsupported in the initial subset");
#else
    (void)path;
    (void)cancel;
    throw std::runtime_error(configuration());
#endif
}
Decoder::~Decoder() = default;
const Metadata &Decoder::metadata() const { return impl_->metadata; }
bool Decoder::next(Decoded &out) {
    out = {};
#ifdef MRR_HAS_FFMPEG
    auto &d = *impl_;
    for (;;) {
        if (d.receiveVideo) {
            const auto result = avcodec_receive_frame(d.video, d.frame);
            if (result == 0) {
                out.video = d.convertVideo();
                av_frame_unref(d.frame);
                return true;
            }
            if (result != AVERROR(EAGAIN) && result != AVERROR_EOF)
                check(result, "Decode video frame");
            d.receiveVideo = false;
        }
        if (d.receiveAudio) {
            const auto result = avcodec_receive_frame(d.audio, d.frame);
            if (result == 0) {
                out.audio = d.convertAudio();
                av_frame_unref(d.frame);
                return true;
            }
            if (result != AVERROR(EAGAIN) && result != AVERROR_EOF)
                check(result, "Decode media audio frame");
            d.receiveAudio = false;
        }
        if (d.flushed) {
            if (d.resample && d.audioNext) {
                AudioFrame tail;
                tail.firstSample = *d.audioNext;
                tail.stereo.resize(32768 * 2);
                auto *data = reinterpret_cast<std::uint8_t *>(tail.stereo.data());
                const auto count = swr_convert(d.resample, &data, 32768, nullptr, 0);
                check(count, "Drain media resampler");
                if (count) {
                    tail.stereo.resize(std::size_t(count) * 2);
                    *d.audioNext += count;
                    out.audio = std::move(tail);
                    return true;
                }
            }
            return false;
        }
        const auto result = av_read_frame(d.format, d.packet);
        if (result == AVERROR_EOF) {
            check(avcodec_send_packet(d.video, nullptr), "Drain video decoder");
            if (d.audio)
                check(avcodec_send_packet(d.audio, nullptr), "Drain audio decoder");
            d.flushed = true;
            d.receiveVideo = true;
            d.receiveAudio = d.audio != nullptr;
            continue;
        }
        check(result, "Read media packet");
        if (d.packet->stream_index == d.videoIndex) {
            const auto sent = avcodec_send_packet(d.video, d.packet);
            av_packet_unref(d.packet);
            check(sent, "Submit video packet");
            d.receiveVideo = true;
        } else if (d.packet->stream_index == d.audioIndex) {
            const auto sent = avcodec_send_packet(d.audio, d.packet);
            av_packet_unref(d.packet);
            check(sent, "Submit media audio packet");
            d.receiveAudio = true;
        } else
            av_packet_unref(d.packet);
    }
#else
    return false;
#endif
}
bool Decoder::seek(double seconds) {
#ifdef MRR_HAS_FFMPEG
    demand(finiteRange(seconds, impl_->metadata.duration), "Media seek outside duration");
    auto &d = *impl_;
    const auto timestamp = std::int64_t(
        std::llround((seconds + d.metadata.startTime) / av_q2d(d.format->streams[d.videoIndex]->time_base)));
    if (av_seek_frame(d.format, d.videoIndex, timestamp, AVSEEK_FLAG_BACKWARD) < 0)
        return false;
    avcodec_flush_buffers(d.video);
    if (d.audio)
        avcodec_flush_buffers(d.audio);
    swr_free(&d.resample);
    d.audioNext.reset();
    d.receiveVideo = d.receiveAudio = d.flushed = false;
    av_packet_unref(d.packet);
    return true;
#else
    (void)seconds;
    return false;
#endif
}
} // namespace mrr::media
