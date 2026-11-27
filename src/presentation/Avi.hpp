// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Recording.hpp>
namespace mrr::recording {
inline constexpr std::string_view privateMarker="MRR_PRIVATE_RECORDING";
class Avi {
  public:
    explicit Avi(const Options &);
    ~Avi();
    bool fits(std::size_t videoBytes,std::size_t audioBytes) const;
    void frame(const RgbaImage &,std::span<const std::int16_t>);
    std::uint64_t finish();
  private:
    struct Impl;std::unique_ptr<Impl> impl_;
};
} // namespace mrr::recording
