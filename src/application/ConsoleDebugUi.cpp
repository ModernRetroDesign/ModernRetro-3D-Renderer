#include "ConsoleDebugUi.hpp"
#ifdef MRR_HAS_ARES
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#endif

#include <imgui.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace mrr {
namespace {
unsigned u8(std::byte value) { return std::to_integer<unsigned>(value); }
int i8(std::byte value) { return std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(u8(value))); }
void showMap(std::span<const std::byte> map) {
    constexpr char hex[] = "0123456789ABCDEF";
    for (std::size_t i = 0; i + 32 <= map.size(); i += 32) {
        char row[32 * 3 + 1]{};
        for (unsigned x = 0; x < 32; ++x) {
            auto tile = u8(map[i + x]);
            row[3 * x] = hex[tile >> 4];
            row[3 * x + 1] = hex[tile & 15];
            row[3 * x + 2] = ' ';
        }
        ImGui::TextUnformatted(row);
    }
}

#ifdef MRR_HAS_ARES
void drawObservation(const IGraphicsExtractor& extractor, const IEmulatorBackend& backend) {
    static constexpr std::array names{"Verified", "Unverified", "Partial", "Unsupported", "Unavailable"};
    if (ImGui::CollapsingHeader("Extraction capabilities")) {
        for (const auto& feature : extractor.capabilities()) {
            ImGui::Text("%s  |  %s", feature.feature.data(), names[static_cast<unsigned>(feature.status)]);
            if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", feature.evidence.data()); }
        }
    }
    const auto frame = extractor.extract(backend);
    if (!frame) { ImGui::TextUnformatted("Waiting for a hardware snapshot"); return; }
    ImGui::Text("Snapshot %llu  |  %u x %u  |  Mode %u", static_cast<unsigned long long>(frame->number),
        frame->nativeWidth, frame->nativeHeight, frame->displayMode);
    const auto transform = [](const GraphicsTransform& affine) {
        ImGui::Text("Affine a/b/c/d  %d / %d / %d / %d", affine.a, affine.b, affine.c, affine.d);
        ImGui::Text("Reference %d, %d  |  fractional bits %u / %u", affine.referenceX, affine.referenceY,
            affine.coefficientFractionBits, affine.referenceFractionBits);
    };
    if (!frame->layers.empty() && ImGui::CollapsingHeader("Tilemap layers")) {
        for (const auto& layer : frame->layers) {
            if (!ImGui::TreeNode(layer.name.c_str())) { continue; }
            ImGui::Text("%u x %u  |  Scroll %d, %d  |  %s", layer.columns, layer.rows,
                layer.scroll.x, layer.scroll.y, layer.visible ? "Enabled" : "Disabled");
            ImGui::Text("Tile size %u x %u  |  Bank %u  |  Priority %u", layer.tileWidth, layer.tileHeight, layer.patternBank, layer.priority);
            if (layer.scroll.perLine || layer.scroll.perColumn) { ImGui::TextUnformatted("Raster scroll varies across the layer"); }
            if (layer.window) {
                ImGui::Text("Window split %u, %u  |  %s / %s", layer.window->splitX, layer.window->splitY,
                    layer.window->extendsRight ? "Right" : "Left", layer.window->extendsDown ? "Down" : "Up");
            }
            if (layer.affine) { transform(*layer.affine); }
            if (!layer.cells.empty()) {
                static int x{}, y{};
                x = std::clamp(x, 0, int(layer.columns) - 1);
                y = std::clamp(y, 0, int(layer.rows) - 1);
                ImGui::SliderInt("Column", &x, 0, int(layer.columns) - 1);
                ImGui::SliderInt("Row", &y, 0, int(layer.rows) - 1);
                const auto& cell = layer.cells[static_cast<size_t>(y) * layer.columns + x];
                ImGui::Text("Pattern %u  |  Palette %u  |  Priority %u", cell.pattern, cell.palette, cell.priority);
                ImGui::Text("Horizontal flip %s  |  Vertical flip %s", cell.flipX ? "On" : "Off", cell.flipY ? "On" : "Off");
            }
            ImGui::TreePop();
        }
    }
    if (!frame->sprites.empty() && ImGui::CollapsingHeader("Hardware sprites")) {
        static int index{};
        index = std::clamp(index, 0, int(frame->sprites.size()) - 1);
        ImGui::SliderInt("Observed sprite", &index, 0, int(frame->sprites.size()) - 1);
        const auto& sprite = frame->sprites[index];
        ImGui::Text("Slot %u  |  X %d Y %d  |  %u x %u%s", sprite.slot, sprite.x, sprite.y, sprite.width, sprite.height,
            sprite.hidden ? "  Hidden" : "");
        ImGui::Text("Tile %u  |  Palette %u  |  Priority %u", sprite.pattern, sprite.palette, sprite.priority);
        ImGui::Text("Horizontal flip %s  |  Vertical flip %s", sprite.flipX ? "On" : "Off", sprite.flipY ? "On" : "Off");
        if (sprite.next) { ImGui::Text("Link to slot %u", *sprite.next); }
        if (sprite.affine) { transform(*sprite.affine); }
    }
    if (!frame->patterns.empty() && ImGui::CollapsingHeader("Patterns")) {
        static int bank{}, tile{};
        bank = std::clamp(bank, 0, int(frame->patterns.size()) - 1);
        ImGui::SliderInt("Pattern bank", &bank, 0, int(frame->patterns.size()) - 1);
        const auto& patterns = frame->patterns[bank];
        if (patterns.tileCount()) {
            tile = std::clamp(tile, 0, int(patterns.tileCount()) - 1);
            ImGui::SliderInt("Pattern index", &tile, 0, int(patterns.tileCount()) - 1);
            if (const auto texels = patterns.pixels(tile)) {
                for (unsigned y = 0; y < 8; ++y) {
                    for (unsigned x = 0; x < 8; ++x) {
                        if (x) { ImGui::SameLine(); }
                        ImGui::Text("%02X", (*texels)[y * 8 + x]);
                    }
                }
            }
        }
    }
    if (!frame->palettes.empty() && ImGui::CollapsingHeader("Palettes")) {
        unsigned id{};
        for (const auto& palette : frame->palettes) {
            for (unsigned i = 0; i < palette.colors.size(); ++i) {
                if (i % 16) { ImGui::SameLine(); }
                ImGui::PushID(id++);
                const auto& color = palette.colors[i];
                ImGui::ColorButton("##entry", {color.red / 255.F, color.green / 255.F, color.blue / 255.F, 1},
                    ImGuiColorEditFlags_NoTooltip, {14, 14});
                if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%u: RGB %u, %u, %u", i, color.red, color.green, color.blue); }
                ImGui::PopID();
            }
        }
    }
    if (!frame->bitmaps.empty() && ImGui::CollapsingHeader("Bitmap surfaces")) {
        for (const auto& bitmap : frame->bitmaps) {
            ImGui::Text("Pixels %u x %u", bitmap.width, bitmap.height);
            if (bitmap.affine) { transform(*bitmap.affine); }
        }
    }
}

void drawNesGraphics(const NesGraphics& hw) {
    ImGui::Text("Snapshot %llu  |  %s mirroring", static_cast<unsigned long long>(hw.frame),
        hw.verticalMirroring ? "vertical" : "horizontal");
    ImGui::Text("Scroll latch $%04X  Fine X %u  Pattern BG %u / OBJ %u",
        hw.reg(0) | (hw.reg(1) << 8), hw.reg(2), hw.reg(3), hw.reg(4));
    ImGui::Text("Render mask %u  Emphasis %u  Sprite size 8 × %u", hw.reg(6), hw.reg(7), hw.reg(5));
    if (ImGui::CollapsingHeader("Nametables and attributes")) {
        static int table{}, x{}, y{};
        ImGui::SliderInt("Logical nametable", &table, 0, 3);
        const auto map = hw.nametable(static_cast<unsigned>(table));
        showMap(map.first(960));
        for (unsigned i = 960; i < 1024; ++i) {
            if (i % 8) { ImGui::SameLine(); }
            ImGui::Text("%02X", u8(map[i]));
        }
        ImGui::SliderInt("Tile column", &x, 0, 31);
        ImGui::SliderInt("Tile row", &y, 0, 29);
        ImGui::Text("Background subpalette %u", hw.backgroundPalette(static_cast<unsigned>(table), x, y));
    }
    if (ImGui::CollapsingHeader("Palette color indices")) {
        for (unsigned address = 0; address < 32; ++address) {
            if (address % 4) { ImGui::SameLine(); }
            ImGui::Text("%02X", hw.colorIndex(address));
            if (ImGui::IsItemHovered()) { ImGui::SetTooltip("PPU $%04X", 0x3f00 + address); }
        }
    }
    if (ImGui::CollapsingHeader("Pattern tables")) {
        static int bank{}, tile{};
        ImGui::SliderInt("Pattern table", &bank, 0, 1);
        ImGui::SliderInt("Tile", &tile, 0, 255);
        for (unsigned y = 0; y < 8; ++y) {
            char row[9]{};
            for (unsigned x = 0; x < 8; ++x) {
                row[x] = static_cast<char>('0' + hw.patternPixel(bank, tile, x, y));
            }
            ImGui::TextUnformatted(row);
        }
    }
    if (ImGui::CollapsingHeader("Object attribute memory")) {
        static int slot{};
        ImGui::SliderInt("OAM slot", &slot, 0, 63);
        const auto s = hw.sprite(slot);
        ImGui::Text("X %u  Y %u  Tile %02X  Palette %u%s", s->x, s->y, s->tile, s->palette, s->hidden ? "  Hidden" : "");
        ImGui::Text("Flip X %s  Flip Y %s  Priority %s", s->flipX ? "Yes" : "No", s->flipY ? "Yes" : "No",
            s->behindBackground ? "Behind background" : "In front");
        for (unsigned y = 0; y < s->height; ++y) {
            char row[9]{};
            for (unsigned x = 0; x < 8; ++x) {
                const auto index = hw.spritePixel(slot, x, y);
                row[x] = index ? static_cast<char>('0' + index) : '.';
            }
            ImGui::TextUnformatted(row);
        }
    }
}
#endif
}

void ConsoleDebugUi::reset() noexcept {
    inspected_.reset();
    visibleBytes_ = 0;
    compare_ = false;
    geometryInspector_.reset();geometrySystem_.clear();
}

void ConsoleDebugUi::drawMemory(const IEmulatorBackend& backend) {
    if (!ImGui::Begin("Console memory", &memory)) { ImGui::End(); return; }
    const auto result = backend.memoryRegions();
    const auto* regions = std::get_if<std::span<const MemoryRegion>>(&result);
    if (!regions || regions->empty()) {
        ImGui::TextUnformatted("No cartridge snapshot");
        ImGui::End();
        return;
    }
    auto found = std::ranges::find(*regions, region_, &MemoryRegion::id);
    if (found == regions->end()) {
        found = regions->begin();
        region_ = found->id;
    }
    bool refresh{};
    if (ImGui::BeginCombo("Region", region_.c_str())) {
        for (const auto& region : *regions) {
            if (ImGui::Selectable(region.id.data(), region.id == region_)) {
                region_ = region.id;
                found = std::ranges::find(*regions, region_, &MemoryRegion::id);
                offset_ = 0;
                refresh = true;
            }
        }
        ImGui::EndCombo();
    }
    const auto& selected = *found;
    const auto bus = selected.addressSpace == MemoryAddressSpace::ppu ? "PPU" :
        selected.addressSpace == MemoryAddressSpace::cpu ? "CPU" : "Region base";
    ImGui::Text("%s $%04llX  |  %zu bytes", bus, static_cast<unsigned long long>(selected.base), selected.size);
    ImGui::Text("Bank %u selected  |  %zu bytes per bank", selected.selectedBank, selected.bankSize);
    ImGui::SetNextItemWidth(140);
    refresh |= ImGui::InputScalar("Offset (hex)", ImGuiDataType_S32, &offset_, nullptr, nullptr, "%04X",
                                  ImGuiInputTextFlags_CharsHexadecimal);
    offset_ = std::clamp(offset_, 0, static_cast<int>(selected.size - 1));
    ImGui::SameLine();
    refresh |= ImGui::Button("Refresh");
    ImGui::Checkbox("Live", &live_);
    const auto counter = backend.frameNumber();
    if (const auto* frame = std::get_if<std::uint64_t>(&counter); frame &&
        (refresh || !inspected_ || (live_ && *inspected_ != *frame))) {
        compare_ = inspected_ && priorRegion_ == region_ && priorOffset_ == static_cast<unsigned>(offset_);
        prior_ = bytes_;
        visibleBytes_ = std::min(bytes_.size(), selected.size - static_cast<unsigned>(offset_));
        const auto read = backend.readMemory(region_, offset_, std::span(bytes_).first(visibleBytes_));
        if (std::holds_alternative<std::monostate>(read)) { inspected_ = *frame; }
        else { reset(); }
        priorRegion_ = region_;
        priorOffset_ = static_cast<unsigned>(offset_);
    }
    if (inspected_) { ImGui::Text("Snapshot frame %llu", static_cast<unsigned long long>(*inspected_)); }
    for (std::size_t i = 0; i < visibleBytes_; ++i) {
        if (i % 8 == 0) { ImGui::Text("%04zX", i + priorOffset_); }
        ImGui::SameLine();
        if (compare_ && bytes_[i] != prior_[i]) { ImGui::TextColored({1, .72F, .25F, 1}, "%02X", u8(bytes_[i])); }
        else { ImGui::Text("%02X", u8(bytes_[i])); }
        if (ImGui::IsItemHovered()) { ImGui::SetTooltip("Offset $%04zX\nUnsigned %u\nSigned %d", i + priorOffset_, u8(bytes_[i]), i8(bytes_[i])); }
    }
    if (visibleBytes_) { ImGui::Text("First byte  %u unsigned  /  %d signed", u8(bytes_[0]), i8(bytes_[0])); }
    ImGui::BeginDisabled(watches_.size() >= 8);
    if (ImGui::Button("Watch offset")) {
        const auto address = static_cast<unsigned>(offset_);
        if (!std::ranges::any_of(watches_, [&](const Watch& watch) { return watch.region == region_ && watch.offset == address; })) {
            watches_.push_back({region_, address});
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Clear watches")) { watches_.clear(); }
    for (const auto& watch : watches_) {
        std::array<std::byte, 1> value{};
        if (std::holds_alternative<std::monostate>(backend.readMemory(watch.region, watch.offset, value))) {
            ImGui::Text("%s + %04X  %02X / %u / %d", watch.region.c_str(), watch.offset, u8(value[0]), u8(value[0]), i8(value[0]));
        } else { ImGui::Text("%s + %04X  unavailable", watch.region.c_str(), watch.offset); }
    }
    ImGui::End();
}

void ConsoleDebugUi::drawGraphics(const IEmulatorBackend& backend) {
    if (!ImGui::Begin("Console graphics", &graphics)) { ImGui::End(); return; }
#ifdef MRR_HAS_ARES
    if (const auto extractor = makeGraphicsExtractor(backend.systemInformation().systemId)) {
        drawObservation(*extractor, backend);
        ImGui::End();
        return;
    }
    if (const auto nes = readNesGraphics(backend)) {
        drawNesGraphics(*nes);
        ImGui::End();
        return;
    }
#endif
#ifdef MRR_HAS_SAMEBOY
    const auto hw = readGameBoyGraphics(backend);
    if (!hw) {
        ImGui::TextUnformatted("No PPU snapshot");
        ImGui::End();
        return;
    }
    ImGui::Text("Snapshot frame %llu  |  VRAM %zu bytes, bank %u", static_cast<unsigned long long>(hw->frame), hw->vramBytes, hw->vramBank);
    ImGui::Text("LCDC %02X  STAT %02X  LY %u  Scroll %u,%u  Window %u,%u",
        hw->reg(0x40), hw->reg(0x41), hw->reg(0x44), hw->reg(0x43), hw->reg(0x42), hw->reg(0x4b), hw->reg(0x4a));
    ImGui::Text("DMG palette registers  BG %02X  OBJ0 %02X  OBJ1 %02X", hw->reg(0x47), hw->reg(0x48), hw->reg(0x49));
    if (hw->colorPalettes && ImGui::CollapsingHeader("Color palette RAM")) {
        const auto palette = [](const auto& bytes) {
            for (std::size_t i = 0; i < bytes.size(); i += 2) {
                if (i % 8) { ImGui::SameLine(); }
                ImGui::Text("%04X", u8(bytes[i]) | (u8(bytes[i + 1]) << 8));
            }
        };
        palette(hw->bgPalette);
        ImGui::Separator();
        palette(hw->objectPalette);
    }
    if (ImGui::CollapsingHeader("Background tile IDs")) { showMap(hw->backgroundMap()); }
    if (ImGui::CollapsingHeader("Window tile IDs")) { showMap(hw->windowMap()); }
    if (ImGui::CollapsingHeader("Sprite attributes")) {
        for (unsigned i = 0; i < hw->oam.size(); i += 4) {
            ImGui::Text("%02u  X %3d  Y %3d  Tile %02X  Attr %02X", i / 4,
                static_cast<int>(u8(hw->oam[i + 1])) - 8, static_cast<int>(u8(hw->oam[i])) - 16,
                u8(hw->oam[i + 2]), u8(hw->oam[i + 3]));
        }
    }
    if (ImGui::CollapsingHeader("Tileset bytes")) {
        static int tile{};
        ImGui::SliderInt("Tile index in bank 0", &tile, 0, 383);
        for (int row = 0; row < 8; ++row) {
            const auto base = static_cast<std::size_t>(tile * 16 + row * 2);
            char colors[9]{};
            for (unsigned x = 0; x < 8; ++x) {
                const auto bit = 7 - x;
                colors[x] = static_cast<char>('0' + ((u8(hw->vram[base]) >> bit) & 1) + 2 * ((u8(hw->vram[base + 1]) >> bit) & 1));
            }
            ImGui::TextUnformatted(colors);
        }
    }
#else
    ImGui::TextUnformatted("No PPU snapshot");
#endif
    ImGui::End();
}

void ConsoleDebugUi::drawAlignment(const RenderScene& scene, const FrameState& frame, unsigned nativeWidth, unsigned nativeHeight,
                                   unsigned scroll, const std::array<std::pair<int, int>, 3>& anchors) {
    if (!ImGui::Begin("Frame alignment", &alignment)) { ImGui::End(); return; }
    ImGui::Text("Frame %llu  |  Scroll X %u", static_cast<unsigned long long>(frame.number), scroll);
    const bool split = scene.sourceView && scene.sourceView->mode == SourceViewMode::split;
    const bool replacement = !scene.sourceView || split;
    const auto screen = ImGui::GetIO().DisplaySize;
    const auto width = static_cast<unsigned>(std::max(1.F, screen.x));
    const auto height = static_cast<unsigned>(std::max(1.F, screen.y));
    const auto left = split ? width / 2 : width;
    const PixelSettings native{nativeWidth, nativeHeight, false, true, false};
    auto rightPanel = split ? pixelViewport(native, width - left, height) :
        scene.pixels.lowResolution ? pixelViewport(scene.pixels, width, height) : Viewport{0, 0, screen.x, screen.y};
    if (split) { rightPanel.x += static_cast<float>(left); }
    const auto basis = clipFromWorld(scene.camera, rightPanel.width / std::max(1.F, rightPanel.height));
    const auto point = [&](Vec3 world) -> std::optional<ImVec2> {
        const auto p = projectToNdc(basis, world);
        if (!p || std::abs(p->x) > 1 || std::abs(p->y) > 1) { return {}; }
        return ImVec2{rightPanel.x + (p->x + 1) * rightPanel.width * .5F,
                      rightPanel.y + (p->y + 1) * rightPanel.height * .5F};
    };
    auto* draw = ImGui::GetForegroundDrawList();
    for (std::size_t i = 0; i < frame.objects.size() && i < 3; ++i) {
        const auto& object = frame.objects[i];
        if (!object.visible) { continue; }
        const auto [x, y] = anchors[i];
        const auto p = object.transform.position;
        ImGui::Text("%s #%llu  LCD %d,%d  World %.2f,%.2f  %s",
            i == 0 ? "Player" : i == 1 ? "Enemy" : "Pickup", static_cast<unsigned long long>(object.id.value_or(0)),
            x, y, p.x, p.y, object.animation ? object.animation->clip.c_str() : "");
        if (scene.sourceView && x >= 0 && static_cast<unsigned>(x) < nativeWidth && y >= 0 && static_cast<unsigned>(y) < nativeHeight) {
            auto settings = native;
            settings.integerScale = !split;
            const auto panel = pixelViewport(settings, left, height);
            draw->AddCircle({panel.x + (x + .5F) * panel.width / nativeWidth, panel.y + (y + .5F) * panel.height / nativeHeight},
                5, IM_COL32(255, 212, 94, 245), 12, 2);
        }
        if (replacement) {
            if (const auto q = point(p)) { draw->AddCircle(*q, 5, IM_COL32(79, 242, 222, 245), 12, 2); }
        }
    }
    static bool collision{};
    ImGui::Checkbox("Collision surface guides", &collision);
    if (collision && replacement && frame.graphics && !frame.graphics->tilemaps.empty()) {
        const auto& map = frame.graphics->tilemaps.front();
        for (std::size_t i = 0; i < map.tiles.size(); ++i) {
            if (map.tiles[i] != 1 && map.tiles[i] != 2) { continue; }
            const auto cell = map.origin + Vec3{static_cast<float>(i % map.columns) * map.cellSize.x,
                (static_cast<float>(i / map.columns) + .5F) * map.cellSize.y, 0};
            const auto a = point(cell - Vec3{map.cellSize.x * .5F, 0, 0});
            const auto b = point(cell + Vec3{map.cellSize.x * .5F, 0, 0});
            if (a && b) { draw->AddLine(*a, *b, IM_COL32(81, 233, 157, 214), 2); }
        }
    }
    ImGui::End();
}

void ConsoleDebugUi::drawGeometry(const IEmulatorBackend& backend, const RenderScene& scene, const FrameState* state) {
#ifdef MRR_HAS_ARES
    const bool ps1=backend.systemInformation().systemId=="ps1";
    const auto sourceNumber=backend.frameNumber();const auto* number=std::get_if<std::uint64_t>(&sourceNumber);
    const bool current=state&&state->geometry&&number&&state->geometry->sourceFrame==*number;
    const auto system=std::string(backend.systemInformation().systemId);
    if(!geometryInspector_ || geometrySystem_!=system) {
        geometrySystem_=system;
        if(ps1)geometryInspector_=std::make_shared<Ps1GraphicsExtractor>();
        else geometryInspector_=std::make_shared<N64GraphicsExtractor>();
    }
    const auto data=current?state->geometry:geometryInspector_->extract(backend);
    ImGui::SetNextWindowPos({425,16},ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({710,680},ImGuiCond_FirstUseEver);
    if(!ImGui::Begin(ps1?"PS1 graphics capture":"N64 graphics capture",&graphics)){ImGui::End();return;}
    constexpr std::array status{"Verified","Partial","Unsupported","Unavailable"};
    ImGui::Text("%s | %s",data->protocol.c_str(),status[static_cast<unsigned>(data->confidence)]);
    ImGui::TextWrapped("%s",data->reason.c_str());
    ImGui::Text("Source %llu | ROM %llu | Draws %zu | Triangles %u (%u textured)",
        static_cast<unsigned long long>(data->sourceFrame),static_cast<unsigned long long>(data->gameFrame),
        data->draws.size(),data->nativeTriangles,data->nativeTexturedTriangles);
    ImGui::Text("GPU words %u | Dropped %u | Unsupported commands %u | Unsupported textures %u",data->nativeWords,data->dropped,data->unsupportedCommands,data->unsupportedTextures);
    if(data->confidence==GraphicsConfidence::verified)
        ImGui::Text("Model/world maximum error %.5f world units",data->worldError);
    else ImGui::TextUnformatted("World alignment unavailable: no independently verified world contract");
    if(data->modelQualification) {
        const auto& q=*data->modelQualification;
        ImGui::Text("Selected model: %u polygons / %u grid nodes; maximum projection error %.3f pixels",
            q.primitives,q.gridVertices,q.maximumProjectionError);
        ImGui::TextWrapped("%s",q.evidence.c_str());
    }
    ImGui::Text("Texture %s",data->textureIdentity.c_str());
    ImGui::TextUnformatted("Normal source: triangle cross product");
    if(data->texture.width&&ImGui::CollapsingHeader("Converted source texture",ImGuiTreeNodeFlags_DefaultOpen)) {
        const auto origin=ImGui::GetCursorScreenPos();constexpr float cell=12;
        auto* tiles=ImGui::GetWindowDrawList();
        for(unsigned y=0;y<data->texture.height;++y)for(unsigned x=0;x<data->texture.width;++x){
            const auto at=(y*data->texture.width+x)*4;const auto& rgba=data->texture.rgba;
            tiles->AddRectFilled({origin.x+x*cell,origin.y+y*cell},{origin.x+(x+1)*cell,origin.y+(y+1)*cell},IM_COL32(rgba[at],rgba[at+1],rgba[at+2],rgba[at+3]));
        }
        ImGui::Dummy({data->texture.width*cell,data->texture.height*cell});
        ImGui::TextUnformatted("Source RGBA16, 8 x 8, point sampled; texture bytes come from the captured task.");
    }
    static bool wire{},normals{},axes{},bounds{},frustum{};static int selected{},triangleIndex{};
    ImGui::Checkbox("Wireframe overlay",&wire);ImGui::SameLine();ImGui::Checkbox("Normals",&normals);
    ImGui::Checkbox("Axes",&axes);ImGui::SameLine();ImGui::Checkbox("Object bounds",&bounds);
    ImGui::Checkbox("Original camera frustum",&frustum);
    ImGui::Text("Semantic match: %s",data->modelQualification?"authored source-group alias; native gameplay identity unavailable":
        current?"verified exact-ROM telemetry":"unavailable; graphics observation only");
    ImGui::Text("Converted textures: %zu",data->textures.size()+(data->texture.width?1:0));
    if(ps1) {
        if(data->sourceProjection && ImGui::TreeNode("Causal GPU/GTE projection candidates")) {
            const auto& evidence=*data->sourceProjection;
            ImGui::Text("GPU observation %llu | Incomplete captured intervals %u | Analysis %.3f ms",
                static_cast<unsigned long long>(evidence.sourceFrame),evidence.incompleteCaptures,evidence.milliseconds);
            for(const auto& age:evidence.ages)
                ImGui::Text("Age %u / GTE frame %llu: %u/%u vertices, %u ambiguous, %u coherent polygons",
                    age.age,static_cast<unsigned long long>(age.observationFrame),age.matchedVertices,
                    age.vertices,age.ambiguousVertices,age.coherentPrimitives);
            ImGui::TextWrapped("Candidate coordinates use native GTE units and exact submitted screen vertices. Different ages remain alternatives. They do not prove world coordinates, gameplay identity, camera recovery or suppression ownership. Capture drops mean coverage is partial.");
            if(!evidence.candidates.empty()) {
                static int candidate{};candidate=std::clamp(candidate,0,int(evidence.candidates.size())-1);
                ImGui::SliderInt("Projection candidate",&candidate,0,int(evidence.candidates.size())-1);
                const auto& c=evidence.candidates[candidate];
                ImGui::Text("Primitive %u | GTE observation %llu / age %u | maximum projection error %.3f pixels",
                    c.primitive,static_cast<unsigned long long>(c.observationFrame),c.age,c.maximumError);
                for(unsigned v=0;v<c.vertexCount;++v)
                    ImGui::Text("v%u: input %.3f %.3f %.3f -> transformed %.3f %.3f %.3f | operation %u / slot %u",
                        v,c.input[v].x,c.input[v].y,c.input[v].z,c.transformed[v].x,c.transformed[v].y,c.transformed[v].z,c.operation[v],c.inputSlot[v]);
            }
            ImGui::TextUnformatted("Regression: M16 PS1 projection association (tests/Ps1.cpp)");
            ImGui::TreePop();
        }
        ImGui::TextWrapped(data->modelQualification?
            "Camera is relative to the selected GTE input model frame. World placement and native entity ownership are unavailable. Raw GP0 remains screen space; exact PS1 rasterization stays in native video.":
            "World/camera recovery requires the independently checked fixture contract. Raw GP0 remains screen space. Exact PS1 blend math/affine rasterization stays in native video.");
        const auto capture=readPs1Capture(backend);
        if(capture) {
            ImGui::Text("GTE %zu | GP0 %zu words | DMA links %zu | seal %u",capture->transforms.size(),capture->gp0.size(),capture->dmaLinks.size(),capture->serial);
            if(ImGui::TreeNode("GPU primitives, draw state and ordering")) {
                static int primitive{};primitive=std::clamp(primitive,0,std::max(0,int(data->primitives.size())-1));
                ImGui::SliderInt("Primitive",&primitive,0,std::max(0,int(data->primitives.size())-1));
                if(!data->primitives.empty()) {const auto& p=data->primitives[primitive];
                    ImGui::Text("Submission %u | opcode %02X | GP0 end word %u | GTE operations before %u",p.order,p.opcode,p.commandWord,p.transformCount);
                    ImGui::Text("Vertices %u | %s | semi %s | blend mode %u",p.vertexCount,p.textured?"textured":"untextured",p.semiTransparent?"yes":"no",p.nativeState[4]);
                    ImGui::Text("Draw area %u,%u .. %u,%u | offset %d,%d",p.nativeState[5],p.nativeState[6],p.nativeState[7],p.nativeState[8],int(p.nativeState[9]<<21)>>21,int(p.nativeState[10]<<21)>>21);
                    ImGui::Text("Texture depth %u | page %u,%u | CLUT %u,%u",p.nativeState[11],p.nativeState[12],p.nativeState[13],p.nativeState[14],p.nativeState[15]);
                    for(unsigned i=0;i<p.vertexCount;++i) ImGui::Text("v%u screen %.0f %.0f | UV %.0f %.0f | RGB %.2f %.2f %.2f",i,p.positions[i].x,p.positions[i].y,p.uv[i].x,p.uv[i].y,p.colors[i].x,p.colors[i].y,p.colors[i].z);
                }
                ImGui::TreePop();
            }
            if(ImGui::TreeNode("GTE RTPS/RTPT registers")) {
                static int selectedGte{};selectedGte=std::clamp(selectedGte,0,std::max(0,int(capture->transforms.size())-1));
                ImGui::SliderInt("GTE operation",&selectedGte,0,std::max(0,int(capture->transforms.size())-1));
                if(!capture->transforms.empty()){const auto& g=capture->transforms[selectedGte];
                    ImGui::Text("PC %08X | instruction %08X | operation sequence %u",g.pc,g.instruction,g.sequence);
                    for(unsigned i=0;i<32;++i)ImGui::Text("R%02u control %08X -> %08X | data %08X -> %08X",i,g.controlBefore[i],g.controlAfter[i],g.dataBefore[i],g.dataAfter[i]);
                }ImGui::TreePop();
            }
            if(ImGui::TreeNode("DMA ordering-table links")) {for(const auto& link:capture->dmaLinks)ImGui::Text("RAM %06X | words %u | next %06X",link[0],link[1]>>24,link[1]&0xffffff);ImGui::TreePop();}
            if(ImGui::TreeNode("Raw GP0 words")) {for(unsigned i=0;i<capture->gp0.size();++i)ImGui::Text("%04u %08X",i,capture->gp0[i]);ImGui::TreePop();}
            if(ImGui::TreeNode("VRAM / CLUT preview")) {
                static int row=480,column{};ImGui::SliderInt("VRAM row",&row,0,511);ImGui::SliderInt("VRAM column",&column,0,992);
                auto* painter=ImGui::GetWindowDrawList();const auto origin=ImGui::GetCursorScreenPos();
                for(unsigned y=0;y<8;++y)for(unsigned x=0;x<32;++x){const auto at=(((row+y)&511)*1024+column+x)*2;
                    const unsigned value=u8(capture->vram[at])|(u8(capture->vram[at+1])<<8);
                    painter->AddRectFilled({origin.x+x*10,origin.y+y*10},{origin.x+(x+1)*10,origin.y+(y+1)*10},IM_COL32((value&31)*255/31,(value>>5&31)*255/31,(value>>10&31)*255/31,255));}
                ImGui::Dummy({320,80});ImGui::TreePop();
            }
        }
        if(ImGui::TreeNode("Decoded VRAM textures")) {
            for(const auto& texture:data->textures){ImGui::TextWrapped("%s",texture.identity.c_str());const auto origin=ImGui::GetCursorScreenPos();auto* painter=ImGui::GetWindowDrawList();
                const auto& image=texture.image;const float cell=std::min(12.F,256.F/std::max(image.width,image.height));
                for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x){const auto at=(y*image.width+x)*4;
                    painter->AddRectFilled({origin.x+x*cell,origin.y+y*cell},{origin.x+(x+1)*cell,origin.y+(y+1)*cell},IM_COL32(image.rgba[at],image.rgba[at+1],image.rgba[at+2],image.rgba[at+3]));}
                ImGui::Dummy({image.width*cell,image.height*cell});
            }ImGui::TreePop();
        }
    }
    ImGui::TextWrapped("Use Graphics controls for depth and shaded-normal render views. Use the existing profile inspector to author and save mappings.");
    if(data->draws.empty()){ImGui::End();return;}
    selected=std::clamp(selected,0,static_cast<int>(data->draws.size())-1);
    ImGui::SliderInt("Captured object",&selected,0,static_cast<int>(data->draws.size())-1);
    const auto& item=data->draws[selected];
    triangleIndex=std::clamp(triangleIndex,0,std::max(0,static_cast<int>(item.mesh.indices.size()/3)-1));
    ImGui::SliderInt("Source triangle",&triangleIndex,0,std::max(0,static_cast<int>(item.mesh.indices.size()/3)-1));
    ImGui::Text("Source ID %llu | %zu vertices / %zu triangles",static_cast<unsigned long long>(item.source),item.mesh.vertices.size(),item.mesh.indices.size()/3);
    ImGui::TextWrapped("Geometry %s",item.geometry.c_str());
    ImGui::Text("Position %.3f %.3f %.3f | Visible %s",item.model.position.x,item.model.position.y,item.model.position.z,item.visible?"yes":"no");
    ImGui::TextUnformatted(data->modelQualification?"GTE inputs: selected model frame. Source ID: authored group alias; gameplay identity unavailable.":
        ps1?"GTE inputs: verified fixture world space. GP0 primitives: screen space.":"RSP packet geometry: model space. RDP edge anchors: screen space.");
    ImGui::TextUnformatted(data->modelQualification?"Camera: model-frame projection checked against GP0. Normals: inferred.":
        ps1?"Object identity: hash-scoped metadata. Camera: GTE with independent telemetry check. Normals: inferred.":"Geometry/camera provenance: recognized graphics task. Normals: inferred. Classification: authored profile label.");
    if(ImGui::TreeNode("Native primitive identifiers")) {
        for(unsigned i=0;i<data->raster.size();++i)ImGui::Text("Primitive %u | GPU word %u | opcode %02x | screen space",i,data->raster[i].commandWord,data->raster[i].opcode);
        ImGui::TreePop();
    }
    const auto screen=ImGui::GetIO().DisplaySize;
    const bool split=scene.sourceView && scene.sourceView->mode==SourceViewMode::split;
    const unsigned width=static_cast<unsigned>(std::max(1.F,screen.x)),height=static_cast<unsigned>(std::max(1.F,screen.y));
    auto viewport=split?pixelViewport({320,240,false,true,false},width-width/2,height):Viewport{0,0,screen.x,screen.y};
    if(split)viewport.x+=static_cast<float>(width/2);
    const auto clip=clipFromWorld(scene.camera,viewport.width/viewport.height);
    const auto point=[&](Vec3 world)->std::optional<ImVec2>{
        const auto p=projectToNdc(clip,world);
        if(!p||p->z<0||p->z>1||std::abs(p->x)>10000||std::abs(p->y)>10000)return {};
        return ImVec2{viewport.x+(p->x+1)*viewport.width*.5F,viewport.y+(p->y+1)*viewport.height*.5F};
    };
    auto* painter=ImGui::GetForegroundDrawList();
    painter->PushClipRect({viewport.x,viewport.y},{viewport.x+viewport.width,viewport.y+viewport.height},true);
    const auto line=[&](Vec3 a,Vec3 b,ImU32 color){const auto p=point(a),q=point(b);if(p&&q)painter->AddLine(*p,*q,color,1);};
    const auto transform=[&](Vec3 p){const float s=std::sin(item.model.rotation.y),c=std::cos(item.model.rotation.y);
        p={p.x*item.model.scale.x,p.y*item.model.scale.y,p.z*item.model.scale.z};
        return item.model.position+Vec3{c*p.x+s*p.z,p.y,-s*p.x+c*p.z};};
    for(std::size_t i=0;i<item.mesh.indices.size();i+=3){
        const auto a=transform(item.mesh.vertices[item.mesh.indices[i]].position),b=transform(item.mesh.vertices[item.mesh.indices[i+1]].position),c=transform(item.mesh.vertices[item.mesh.indices[i+2]].position);
        if(wire){line(a,b,IM_COL32(80,240,220,220));line(b,c,IM_COL32(80,240,220,220));line(c,a,IM_COL32(80,240,220,220));}
        if(i/3==static_cast<unsigned>(triangleIndex)){line(a,b,IM_COL32(255,220,80,255));line(b,c,IM_COL32(255,220,80,255));line(c,a,IM_COL32(255,220,80,255));}
        if(normals){const auto center=(a+b+c)*(1.F/3);line(center,center+normalized(cross(b-a,c-a),{0,1,0})*.4F,IM_COL32(255,150,80,240));}
    }
    if(axes){line(item.model.position,item.model.position+Vec3{1,0,0},IM_COL32(255,60,60,255));line(item.model.position,item.model.position+Vec3{0,1,0},IM_COL32(60,255,60,255));line(item.model.position,item.model.position+Vec3{0,0,1},IM_COL32(60,110,255,255));}
    if(bounds){std::array<Vec3,8> corners;for(unsigned i=0;i<8;++i)corners[i]={i&1?item.bounds.max.x:item.bounds.min.x,i&2?item.bounds.max.y:item.bounds.min.y,i&4?item.bounds.max.z:item.bounds.min.z};
        for(unsigned i=0;i<8;++i)for(unsigned axis=1;axis<=4;axis*=2)if(!(i&axis))line(corners[i],corners[i|axis],IM_COL32(255,220,80,220));}
    if(frustum&&data->camera){
        const auto& camera=*data->camera;const auto basis=cameraBasis(camera);std::array<Vec3,8> corners;
        for(unsigned plane=0;plane<2;++plane){const float distance=plane?camera.farPlane:camera.nearPlane;
            const float h=std::tan(camera.verticalFov*.5F)*distance,w=h*4.F/3;
            for(unsigned i=0;i<4;++i)corners[plane*4+i]=camera.eye+basis.forward*distance+basis.right*(i&1?w:-w)+basis.up*(i&2?h:-h);}
        for(unsigned i=0;i<4;++i){line(corners[i],corners[i+4],IM_COL32(255,110,230,220));
            for(unsigned bit=1;bit<=2;bit*=2)if(!(i&bit)){line(corners[i],corners[i|bit],IM_COL32(255,110,230,220));line(corners[i+4],corners[(i|bit)+4],IM_COL32(255,110,230,220));}}
    }
    painter->PopClipRect();
    ImGui::End();
#else
    (void)backend;(void)scene;(void)state;
#endif
}
void ConsoleDebugUi::draw(const IEmulatorBackend& backend, const RenderScene& scene, const FrameState* frame) {
    if (memory) { drawMemory(backend); }
    if (graphics && (backend.systemInformation().systemId=="n64"||backend.systemInformation().systemId=="ps1")) { drawGeometry(backend,scene,frame); return; }
    if (graphics) { drawGraphics(backend); }
    if (!alignment) { return; }
    if (frame) {
        std::array<std::pair<int, int>, 3> anchors{};
#ifdef MRR_HAS_ARES
        if (const auto extractor = makeGraphicsExtractor(backend.systemInformation().systemId)) {
            if (const auto capture = extractor->extract(backend); capture && capture->number == frame->number && !capture->layers.empty()) {
                for (unsigned i = 0; i < anchors.size(); ++i) {
                    const auto sprite = std::ranges::find(capture->sprites, i, &SpritePrimitive::slot);
                    anchors[i] = sprite == capture->sprites.end() || sprite->hidden ? std::pair{-1, -1} :
                        std::pair{sprite->x + 4, sprite->y + 8};
                }
                drawAlignment(scene, *frame, capture->nativeWidth, capture->nativeHeight, unsigned(capture->layers[0].scroll.x), anchors);
                return;
            }
        }
        if (const auto capture = readNesGraphics(backend); capture && frame->number == capture->frame) {
            for (unsigned i = 0; i < anchors.size(); ++i) {
                const auto s = capture->sprite(i);
                anchors[i] = {static_cast<int>(s->x + 4), static_cast<int>(s->y + 8)};
            }
            drawAlignment(scene, *frame, nesWidth, nesHeight, (capture->reg(0) & 31) * 8 + capture->reg(2), anchors);
            return;
        }
#endif
#ifdef MRR_HAS_SAMEBOY
        if (const auto capture = readGameBoyGraphics(backend); capture && frame->number == capture->frame) {
            for (unsigned i = 0; i < anchors.size(); ++i) {
                anchors[i] = {static_cast<int>(u8(capture->oam[i * 4 + 1])) - 4, static_cast<int>(u8(capture->oam[i * 4])) - 8};
            }
            drawAlignment(scene, *frame, 160, 144, capture->reg(0x43), anchors);
            return;
        }
#endif
    }
    if (ImGui::Begin("Frame alignment", &alignment)) { ImGui::TextUnformatted("Waiting for a matching decoded frame"); }
    ImGui::End();
}
} // namespace mrr
