#include "SpriteAssets.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace mrr {
namespace {

unsigned pngInteger(const std::uint8_t* bytes) {
    return (static_cast<unsigned>(bytes[0]) << 24U) | (static_cast<unsigned>(bytes[1]) << 16U) |
           (static_cast<unsigned>(bytes[2]) << 8U) | bytes[3];
}

}  // namespace

std::filesystem::path demoAtlasPath() {
    const char* base = SDL_GetBasePath();
    if (!base) { throw std::runtime_error(std::string("Locating the application directory: ") + SDL_GetError()); }
    const std::string_view path(base);
    return std::filesystem::path(std::u8string(path.begin(), path.end())) / "assets/demo/robots.json";
}

RgbaImage loadAtlasImage(const SpriteAtlas& atlas) {
    if(atlas.texture.extension()==".rgba"){
        if(!atlas.width||!atlas.height||std::uint64_t(atlas.width)*atlas.height>16*1024*1024)throw std::runtime_error("Atlas RGBA extent exceeds limit");
        std::ifstream raw(atlas.texture,std::ios::binary|std::ios::ate);const auto bytes=std::size_t(atlas.width)*atlas.height*4;
        if(raw.tellg()!=std::streampos(bytes))throw std::runtime_error("Atlas RGBA byte count differs from dimensions");
        RgbaImage result{atlas.width,atlas.height,std::vector<std::uint8_t>(bytes)};raw.seekg(0);
        if(!raw.read(reinterpret_cast<char*>(result.rgba.data()),std::streamsize(bytes)))throw std::runtime_error("Atlas RGBA read failed");return result;
    }
    std::ifstream input(atlas.texture, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size < 24 || size > 64 * 1024 * 1024) { throw std::runtime_error("Sprite PNG missing or outside the file size limit"); }
    std::vector<std::uint8_t> png(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(png.data()), size)) { throw std::runtime_error("Could not read sprite PNG"); }
    constexpr std::array<std::uint8_t, 16> header{137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    if (!std::equal(header.begin(), header.end(), png.begin())) { throw std::runtime_error("Sprite texture is not a PNG image"); }
    if (pngInteger(png.data() + 16) != atlas.width || pngInteger(png.data() + 20) != atlas.height) {
        throw std::runtime_error("Sprite PNG dimensions do not match the atlas metadata");
    }
    auto* io = SDL_IOFromConstMem(png.data(), png.size());
    if (!io) { throw std::runtime_error(std::string("Opening sprite PNG bytes: ") + SDL_GetError()); }
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    const Surface decoded(SDL_LoadPNG_IO(io, true), SDL_DestroySurface);
    if (!decoded) { throw std::runtime_error(std::string("Decoding sprite PNG: ") + SDL_GetError()); }
    const Surface rgba(SDL_ConvertSurface(decoded.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba) { throw std::runtime_error(std::string("Converting sprite PNG: ") + SDL_GetError()); }
    const auto row = static_cast<std::size_t>(atlas.width) * 4;
    if (rgba->w != static_cast<int>(atlas.width) || rgba->h != static_cast<int>(atlas.height) ||
        rgba->pitch < 0 || static_cast<std::size_t>(rgba->pitch) < row) {
        throw std::runtime_error("Sprite PNG decoder returned an invalid extent or pitch");
    }
    RgbaImage image{atlas.width, atlas.height, std::vector<std::uint8_t>(row * atlas.height)};
    if (!SDL_LockSurface(rgba.get())) { throw std::runtime_error(std::string("Locking sprite PNG pixels: ") + SDL_GetError()); }
    const auto* pixels = static_cast<const std::uint8_t*>(rgba->pixels);
    for (unsigned y = 0; y < atlas.height; ++y) {
        std::memcpy(image.rgba.data() + y * row, pixels + static_cast<std::size_t>(y) * rgba->pitch, row);
    }
    SDL_UnlockSurface(rgba.get());
    return image;
}

}  // namespace mrr
