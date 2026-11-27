// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ImageIO.hpp>
#include <algorithm>
#include <stdexcept>
namespace mrr {
std::vector<std::byte> encodePng(const RgbaImage &image) {
    if (!image.width || !image.height || image.width > 8192 || image.height > 8192 ||
        image.rgba.size() != std::size_t(image.width) * image.height * 4)
        throw std::runtime_error("Invalid screenshot dimensions or byte count");
    std::vector<std::byte> out;
    for (unsigned b : {137, 80, 78, 71, 13, 10, 26, 10})
        out.push_back(std::byte(b));
    const auto be = [](std::vector<std::byte> &v, std::uint32_t x) {
        for (int i = 3; i >= 0; --i)
            v.push_back(std::byte((x >> (8 * i)) & 255));
    };
    const auto chunk = [&](const char *name, const std::vector<std::byte> &bytes) {
        be(out, std::uint32_t(bytes.size()));
        const auto start = out.size();
        for (unsigned i = 0; i < 4; ++i)
            out.push_back(std::byte(name[i]));
        out.insert(out.end(), bytes.begin(), bytes.end());
        std::uint32_t crc = 0xffffffffU;
        for (std::size_t i = start; i < out.size(); ++i) {
            crc ^= std::to_integer<unsigned>(out[i]);
            for (unsigned b = 0; b < 8; ++b)
                crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320U : 0);
        }
        be(out, crc ^ 0xffffffffU);
    };
    std::vector<std::byte> header;
    be(header, image.width);
    be(header, image.height);
    for (unsigned b : {8, 6, 0, 0, 0})
        header.push_back(std::byte(b));
    chunk("IHDR", header);
    std::vector<std::byte> raw;
    for (unsigned y = 0; y < image.height; ++y) {
        raw.push_back(std::byte{});
        for (std::size_t x = 0; x < std::size_t(image.width) * 4; ++x)
            raw.push_back(std::byte(image.rgba[std::size_t(y) * image.width * 4 + x]));
    }
    std::vector<std::byte> z{std::byte{0x78}, std::byte{0x01}};
    for (std::size_t at = 0; at < raw.size();) {
        const auto n = std::uint16_t(std::min(std::size_t(65535), raw.size() - at));
        z.push_back(std::byte(at + n == raw.size() ? 1 : 0));
        z.push_back(std::byte(n & 255));
        z.push_back(std::byte(n >> 8));
        z.push_back(std::byte((~n) & 255));
        z.push_back(std::byte((~n >> 8) & 255));
        z.insert(z.end(), raw.begin() + at, raw.begin() + at + n);
        at += n;
    }
    std::uint32_t a = 1, b = 0;
    for (auto v : raw) {
        a = (a + std::to_integer<unsigned>(v)) % 65521;
        b = (b + a) % 65521;
    }
    be(z, (b << 16) | a);
    chunk("IDAT", z);
    chunk("IEND", {});
    return out;
}
} // namespace mrr
