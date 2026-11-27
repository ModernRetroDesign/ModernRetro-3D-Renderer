// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <ModernRetro3dRenderer/SaveState.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <cstring>
#include <stdexcept>

namespace mrr::savestate {
inline bool seal(Image &image) {
    const auto payload=cartridgeSha256(image.payload),adapter=cartridgeSha256(image.adapter);
    if(!payload||!adapter)return false;
    image.payloadSha256=*payload;image.adapterSha256=*adapter;return true;
}
inline bool intact(const Image &image) {
    return !image.payload.empty() && image.payload.size()<=maxPayloadBytes && image.adapter.size()<=maxAdapterBytes &&
        cartridgeSha256(image.payload)==std::optional(image.payloadSha256) &&
        cartridgeSha256(image.adapter)==std::optional(image.adapterSha256);
}
// A bounded adapter-owned cache of the last published native video. The native
// serializer need not contain the frontend's framebuffer. Audio is deliberately
// not replayed: a restored timeline starts a fresh output queue.
inline std::vector<std::uint8_t> publication(const VideoFrame &video) {
    if(video.width > 2048 || video.height > 2048 || video.rowBytes != video.width * 4 ||
       video.rgba8.size() != std::size_t(video.rowBytes) * video.height || video.rgba8.size() > maxAdapterBytes-16)
        throw std::runtime_error("Published native framebuffer exceeds state cache limits");
    std::vector<std::uint8_t> result(16+video.rgba8.size());
    const std::uint32_t values[]{1,video.width,video.height,static_cast<std::uint32_t>(video.boundary)};
    for(unsigned i=0;i<4;++i)for(unsigned b=0;b<4;++b)result[i*4+b]=std::uint8_t(values[i]>>(8*b));
    std::memcpy(result.data()+16,video.rgba8.data(),video.rgba8.size());
    return result;
}
struct PublishedVideo { unsigned width{},height{};VideoBoundary boundary{};std::vector<std::uint8_t> pixels; };
inline PublishedVideo publication(std::span<const std::uint8_t> bytes) {
    if(bytes.size()<16 || bytes.size()>maxAdapterBytes)throw std::runtime_error("Invalid adapter publication cache");
    const auto word=[&](unsigned n){std::uint32_t v{};for(unsigned b=0;b<4;++b)v|=std::uint32_t(bytes[n*4+b])<<(8*b);return v;};
    const auto w=word(1),h=word(2),boundary=word(3);
    if(word(0)!=1 || !w || !h || w>2048 || h>2048 || boundary>static_cast<unsigned>(VideoBoundary::repeated) ||
       bytes.size()!=16+std::size_t(w)*h*4)throw std::runtime_error("Invalid adapter video dimensions/version");
    return {w,h,static_cast<VideoBoundary>(boundary),{bytes.begin()+16,bytes.end()}};
}
} // namespace mrr::savestate
