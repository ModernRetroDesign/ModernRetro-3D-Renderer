#pragma once
#include <cstdint>
// Private upstream observers. They copy bounded data and never modify emulated state.
void mrrN64Dma(std::uint32_t dram, std::uint32_t local, std::uint32_t size, bool imem);
void mrrN64Rdp(const std::uint32_t* words, std::uint32_t count);
