#pragma once
#include <cstdint>
void mrrPs1Render(const void*);
void mrrPs1Word(uint32_t);
void mrrPs1Dma(uint32_t address, uint32_t tag);
void mrrPs1Gte(bool before);
void mrrPs1Seal();
void mrrPs1Blank();
struct MrrPs1GteScope {
    MrrPs1GteScope() { mrrPs1Gte(true); }
    ~MrrPs1GteScope() { mrrPs1Gte(false); }
};
