#include "PresentationUi.hpp"
#include "ArenaInput.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr const char* presentations[] = {"Hybrid platformer", "Mesh platformer", "2D platformer", "Scripted courtyard", "3D arena"};
constexpr const char* cameras[] = {"Follow camera", "Fixed side view", "Fixed 3D angle", "Free camera"};
constexpr const char* billboards[] = {"Screen facing", "Upright", "Fixed plane"};

const SpriteInstance* inspected(const RenderScene& scene, unsigned selected) {
    for (const auto& sprite : scene.sprites) {
        if (sprite.source && !sprite.clip.empty() && selected-- == 0) { return &sprite; }
    }
    return nullptr;
}
}  // namespace

void presentationPanel(PresentationUi& settings, const RenderScene& scene, const IRenderer& renderer,
                       const SpriteAtlas* atlas, double spriteMilliseconds) {
    ImGui::TextUnformatted(presentations[static_cast<int>(settings.scene.mode)]);
    if (settings.scene.mode == PresentationMode::flat) { ImGui::TextUnformatted("Screen-space camera"); }
    else {
        ImGui::Text("%s / %s", cameras[static_cast<int>(settings.camera.mode)],
                    scene.camera.projection == Projection::perspective ? "Perspective" : "Orthographic");
    }
    ImGui::Text("%zu meshes / %zu sprites", scene.meshes.size(), scene.sprites.size());
    if (const auto gpu = renderer.gpuFrameMilliseconds()) {
        ImGui::Text("Sprites CPU %.3f ms / GPU %.2f ms", spriteMilliseconds, *gpu);
    } else { ImGui::Text("Sprites CPU %.3f ms", spriteMilliseconds); }
    if (!atlas) { ImGui::TextUnformatted("Sprite atlas unavailable"); }
    const auto* actor = inspected(scene, settings.inspectedActor);
    if (!actor) { actor = inspected(scene, 0); }
    if (actor) {
        ImGui::Text("%.*s  |  view %u/%u  |  cell %u", static_cast<int>(actor->clip.size()), actor->clip.data(),
                    actor->direction + 1, actor->directionCount, actor->frame);
    }

    if (!ImGui::CollapsingHeader("Presentation controls")) { return; }
    int mode = static_cast<int>(settings.scene.mode);
    if (ImGui::Combo("Scene", &mode, presentations, IM_ARRAYSIZE(presentations))) {
        const auto selected = static_cast<PresentationMode>(mode);
        settings.scene.mode = !atlas && selected != PresentationMode::arena ? PresentationMode::meshes : selected;
    }
    int camera = static_cast<int>(settings.camera.mode);
    if (ImGui::Combo("Camera", &camera, cameras, IM_ARRAYSIZE(cameras))) { settings.camera.mode = static_cast<CameraMode>(camera); }
    bool orthographic = settings.camera.projection == Projection::orthographic;
    if (ImGui::Checkbox("Orthographic", &orthographic)) {
        settings.camera.projection = orthographic ? Projection::orthographic : Projection::perspective;
    }
    if (settings.camera.mode == CameraMode::free) {
        ImGui::TextUnformatted(settings.scene.mode == PresentationMode::arena ? "Home/End dolly  J/L strafe  PgUp/PgDn height"
            : "W/S dolly  J/L strafe  Q/E height");
        ImGui::TextUnformatted("U/N yaw    I/K pitch");
    }
    if (ImGui::TreeNode("Camera lens")) {
        constexpr float toDegrees = 180 / std::numbers::pi_v<float>;
        ImGui::Text("Camera eye %.2f, %.2f, %.2f", scene.camera.eye.x, scene.camera.eye.y, scene.camera.eye.z);
        float degrees = settings.camera.verticalFov * toDegrees;
        if (ImGui::SliderFloat("FOV", &degrees, 24, 100, "%.0f deg")) { settings.camera.verticalFov = degrees / toDegrees; }
        ImGui::SliderFloat("Ortho height", &settings.camera.orthoHeight, 3, 30);
        ImGui::SliderFloat("Near", &settings.camera.nearPlane, 0.02F, 2);
        ImGui::SliderFloat("Far", &settings.camera.farPlane, 15, 200);
        float offset[]{settings.camera.followOffset.x, settings.camera.followOffset.y, settings.camera.followOffset.z};
        if (ImGui::DragFloat3("Follow offset", offset, 0.05F)) { settings.camera.followOffset = {offset[0], offset[1], offset[2]}; }
        ImGui::Checkbox("Interpolate poses", &settings.interpolate);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Vulkan device")) {
        const auto name = renderer.deviceName();
        ImGui::TextUnformatted(name.data(), name.data() + name.size());
        ImGui::Text("Khronos validation %s", renderer.validationEnabled() ? "on" : "off");
        ImGui::TreePop();
    }
    ImGui::BeginDisabled(!atlas);
    if (ImGui::TreeNode("Sprites and depth")) {
        constexpr const char* orientations[]{"Asset default", "Screen facing", "Upright", "Fixed plane"};
        int billboard = settings.scene.billboard ? 1 + static_cast<int>(*settings.scene.billboard) : 0;
        if (ImGui::Combo("Billboard", &billboard, orientations, IM_ARRAYSIZE(orientations))) {
            settings.scene.billboard = billboard ? std::optional(static_cast<Billboard>(billboard - 1)) : std::nullopt;
        }
        bool alpha = settings.scene.style.blend == SpriteBlend::alpha;
        if (ImGui::Checkbox("Alpha blend", &alpha)) {
            settings.scene.style.blend = alpha ? SpriteBlend::alpha : SpriteBlend::cutout;
            settings.scene.style.depthWrite = !alpha;
            settings.scene.style.alphaCutoff = alpha ? 0.0F : 0.5F;
        }
        ImGui::Checkbox("Depth test", &settings.scene.style.depthTest);
        ImGui::BeginDisabled(!settings.scene.style.depthTest);
        ImGui::Checkbox("Depth writes", &settings.scene.style.depthWrite);
        ImGui::EndDisabled();
        ImGui::SliderFloat("Alpha cutoff", &settings.scene.style.alphaCutoff, 0, 1);
        ImGui::Checkbox("Bounds, anchors and axes", &settings.guides);
        ImGui::Checkbox("Atlas preview", &settings.showAtlas);
        if (inspected(scene, 1) && ImGui::BeginCombo("Inspect", actor ? std::to_string(actor->source.value()).c_str() : "Actor")) {
            unsigned i = 0;
            for (const auto& sprite : scene.sprites) {
                if (!sprite.source || sprite.clip.empty()) { continue; }
                if (ImGui::Selectable(std::to_string(*sprite.source).c_str(), settings.inspectedActor == i)) { settings.inspectedActor = i; }
                ++i;
            }
            ImGui::EndCombo();
        }
        if (actor) {
            ImGui::Text("%s / %s", billboards[static_cast<int>(actor->billboard)],
                        actor->space == SpriteSpace::world ? "World" : "Screen");
            ImGui::Text("Anchor %.2f, %.2f, %.2f", actor->position.x, actor->position.y, actor->position.z);
            if (actor->space == SpriteSpace::world) {
                ImGui::Text("Camera depth %.2f", dot(actor->position - scene.camera.eye, cameraBasis(scene.camera).forward));
            }
        }
        ImGui::TreePop();
    }
    ImGui::EndDisabled();
    if (ImGui::TreeNode("Pixel presentation")) {
        bool linear = settings.scene.style.filter == SpriteFilter::linear;
        if (ImGui::Checkbox("Linear texture filter", &linear)) { settings.scene.style.filter = linear ? SpriteFilter::linear : SpriteFilter::nearest; }
        auto& pixels = settings.scene.pixels;
        ImGui::Checkbox("Render to logical resolution", &pixels.lowResolution);
        ImGui::Checkbox("Preserve aspect ratio", &pixels.preserveAspect);
        ImGui::BeginDisabled(!pixels.preserveAspect);
        ImGui::Checkbox("Integer scaling", &pixels.integerScale);
        ImGui::EndDisabled();
        ImGui::Checkbox("Snap screen sprites", &pixels.snapScreenSprites);
        int size[]{static_cast<int>(pixels.width), static_cast<int>(pixels.height)};
        if (ImGui::DragInt2("Logical size", size, 1, 80, 1920)) {
            pixels.width = static_cast<unsigned>(std::clamp(size[0], 80, 1920));
            pixels.height = static_cast<unsigned>(std::clamp(size[1], 80, 1920));
        }
        ImGui::TreePop();
    }
}

void presentationGuides(const PresentationUi& settings, const RenderScene& scene, const IRenderer& renderer,
                        const SpriteAtlas* atlas, TextureId texture, const FrameState* arena) {
    const auto* actor = inspected(scene, settings.inspectedActor);
    if (!actor) { actor = inspected(scene, 0); }
    if (settings.guides || (arena && settings.arena.collisionGuides)) {
        const auto& io = ImGui::GetIO();
        const auto w = static_cast<unsigned>(io.DisplaySize.x * io.DisplayFramebufferScale.x);
        const auto h = static_cast<unsigned>(io.DisplaySize.y * io.DisplayFramebufferScale.y);
        if (w && h) {
            const float iw = 1.0F / io.DisplayFramebufferScale.x, ih = 1.0F / io.DisplayFramebufferScale.y;
            const auto pixel = pixelViewport(scene.pixels, w, h);
            const auto world = scene.pixels.lowResolution ? pixel : Viewport{0, 0, static_cast<float>(w), static_cast<float>(h)};
            const float aspect = scene.pixels.lowResolution ? static_cast<float>(scene.pixels.width) / static_cast<float>(scene.pixels.height)
                                                          : world.width / world.height;
            const auto matrix = clipFromWorld(scene.camera, aspect);
            const auto project = [&](Vec3 p, SpriteSpace space) -> std::optional<ImVec2> {
                if (space == SpriteSpace::screen) {
                    return ImVec2((pixel.x + p.x * pixel.width / static_cast<float>(scene.pixels.width)) * iw,
                                  (pixel.y + p.y * pixel.height / static_cast<float>(scene.pixels.height)) * ih);
                }
                const auto clip = projectToNdc(matrix, p);
                if (!clip || clip->z < 0 || clip->z > 1) { return std::nullopt; }
                return ImVec2((world.x + (clip->x + 1) * world.width * 0.5F) * iw,
                              (world.y + (clip->y + 1) * world.height * 0.5F) * ih);
            };
            auto* draw = ImGui::GetBackgroundDrawList();
            const auto line = [&](Vec3 from, Vec3 to, SpriteSpace space, ImU32 color) {
                const auto a = project(from, space), b = project(to, space);
                if (a && b) { draw->AddLine(*a, *b, color, 1.5F); }
            };
            if (settings.guides && settings.scene.mode != PresentationMode::flat) {
                line({}, {1, 0, 0}, SpriteSpace::world, IM_COL32(255, 75, 80, 240));
                line({}, {0, 1, 0}, SpriteSpace::world, IM_COL32(83, 255, 142, 240));
                line({}, {0, 0, 1}, SpriteSpace::world, IM_COL32(81, 161, 255, 240));
                const auto focus = scene.camera.target;
                line(focus - cameraBasis(scene.camera).forward, focus, SpriteSpace::world, IM_COL32(155, 186, 255, 230));
            }
            if (settings.guides && actor) {
                const auto [o, r, d] = spritePlane(*actor, scene.camera, scene.pixels.snapScreenSprites);
                constexpr auto color = IM_COL32(255, 217, 101, 240);
                line(o, o + r, actor->space, color);
                line(o + r, o + r + d, actor->space, color);
                line(o + r + d, o + d, actor->space, color);
                line(o + d, o, actor->space, color);
                if (const auto anchor = project(actor->position, actor->space)) { draw->AddCircleFilled(*anchor, 3, color); }
                if (actor->space == SpriteSpace::world) {
                    line(actor->position, actor->position + Vec3{std::sin(actor->yaw), 0, std::cos(actor->yaw)},
                         SpriteSpace::world, IM_COL32(253, 118, 206, 240));
                }
            }
            if (arena && settings.arena.collisionGuides && arena->world) {
                const auto bounds = [&](const Bounds& value, ImU32 color) {
                    std::array<Vec3, 8> corners{};
                    for (unsigned i = 0; i < corners.size(); ++i) {
                        corners[i] = {i & 1 ? value.max.x : value.min.x, i & 2 ? value.max.y : value.min.y,
                                      i & 4 ? value.max.z : value.min.z};
                        for (const unsigned axis : {1U, 2U, 4U}) {
                            if (i & axis) { line(corners[i - axis], corners[i], SpriteSpace::world, color); }
                        }
                    }
                };
                for (const auto& solid : *arena->world->terrain) { bounds(solid.bounds, IM_COL32(117, 167, 236, 160)); }
                for (const auto& object : arena->objects) {
                    if (object.actor) {
                        const auto& state = *object.actor;
                        bounds(state.bounds, state.grounded ? IM_COL32(72, 231, 149, 215) : IM_COL32(255, 192, 96, 215));
                        if (state.attackBounds) { bounds(*state.attackBounds, IM_COL32(255, 95, 74, 245)); }
                        if (state.surfaceBelow) {
                            const auto p = object.transform.position;
                            line(p + Vec3{0, 0.12F, 0}, {p.x, *state.surfaceBelow, p.z}, SpriteSpace::world, IM_COL32(75, 228, 235, 225));
                        }
                    }
                    if (object.trigger) { bounds(*object.trigger, IM_COL32(222, 149, 250, 205)); }
                    if (object.type == ObjectType::gate) {
                        const auto half = object.transform.scale * 0.5F;
                        bounds({object.transform.position - half, object.transform.position + half}, IM_COL32(252, 142, 102, 210));
                    }
                }
            }
        }
    }
    if (settings.showAtlas && atlas && renderer.atlasPreview(texture)) {
        ImGui::SetNextWindowSize({380, 365}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Sprite atlas")) {
            const float width = std::max(1.0F, ImGui::GetContentRegionAvail().x);
            const float height = width * static_cast<float>(atlas->height) / static_cast<float>(atlas->width);
            ImGui::Image(renderer.atlasPreview(texture), {width, height});
            if (actor) {
                const auto corner = ImGui::GetItemRectMin();
                const auto uv = atlas->uv(actor->frame);
                ImGui::GetWindowDrawList()->AddRect(ImVec2(corner.x + uv.u0 * width, corner.y + uv.v0 * height),
                    ImVec2(corner.x + uv.u1 * width, corner.y + uv.v1 * height), IM_COL32(255, 211, 90, 255), 0, 0, 2);
            }
        }
        ImGui::End();
    }
}

void arenaPanel(PresentationUi& settings, const FrameState& frame, const ArenaPresentation& arena, ArenaInput& input) {
    if (!frame.world || frame.objects.empty()) { return; }
    const auto& player = frame.objects.front();
    const auto& state = *player.actor;
    const auto enemyCount = std::ranges::count_if(frame.objects, [](const ObjectState& object) {
        return object.type == ObjectType::enemy && object.actor && object.actor->health;
    });
    ImGui::Text("Health %u/%u  |  Enemies %d  |  Crystals %u", state.health, state.maxHealth, static_cast<int>(enemyCount), frame.player->collectibles);
    ImGui::Text("%s  |  Gate %s", frame.world->checkpointReached ? "Checkpoint active" : "Checkpoint ahead",
                frame.world->gateOpen ? "open" : "locked");
    ImGui::TextUnformatted("WASD move   Shift run   Space jump");
    ImGui::TextUnformatted("F melee   X shoot   E interact");
    ImGui::TextUnformatted("U/N orbit   I/K pitch");
    if (!ImGui::CollapsingHeader("Arena diagnostics")) { return; }
    const auto p = player.transform.position, v = player.velocity.value_or(Vec3{});
    ImGui::Text("Position %.2f, %.2f, %.2f", p.x, p.y, p.z);
    ImGui::Text("Velocity %.2f, %.2f, %.2f", v.x, v.y, v.z);
    ImGui::Text("Yaw %.1f deg  |  %s", player.transform.rotation.y * (180.0F / std::numbers::pi_v<float>),
                state.grounded ? "Grounded" : "Airborne");
    ImGui::Text("%u contacts  |  %u projectiles", frame.world->collisionContacts, frame.world->activeProjectiles);
    auto& cam = settings.arenaCamera;
    if (ImGui::TreeNode("Arena camera")) {
        ImGui::SliderFloat("Follow distance", &cam.distance, 2.5F, 16);
        ImGui::SliderFloat("Follow smoothing", &cam.smoothing, 0, 26);
        ImGui::Checkbox("Avoid walls", &cam.avoidWalls);
        ImGui::Checkbox("Camera-relative movement", &cam.cameraRelativeMovement);
        ImGui::TreePop();
    }
    constexpr const char* modes[]{"Sprites", "Meshes", "Mixed"};
    int mode = static_cast<int>(settings.arena.mode);
    if (ImGui::Combo("Characters", &mode, modes, IM_ARRAYSIZE(modes))) { settings.arena.mode = static_cast<CharacterMode>(mode); }
    constexpr const char* kinds[]{"Player", "Patrol", "Ranged", "Flying"};
    constexpr const char* states[]{"patrol", "approach", "retreat", "circle", "attack", "dead"};
    if (ImGui::TreeNode("Actors")) {
        for (const auto& object : frame.objects) {
            if (!object.actor || !object.id) { continue; }
            ImGui::PushID(static_cast<int>(*object.id));
            const auto& actor = *object.actor;
            ImGui::Text("%s #%llu  %u HP  %s", kinds[static_cast<unsigned>(actor.kind)],
                static_cast<unsigned long long>(*object.id), actor.health, object.type == ObjectType::enemy ? states[static_cast<unsigned>(actor.ai)] : "");
            int choice = 0;
            if (const auto found = settings.arena.spriteOverrides.find(*object.id); found != settings.arena.spriteOverrides.end()) {
                choice = found->second ? 1 : 2;
            }
            if (ImGui::Combo("Representation", &choice, "Inherit\0Sprite\0Mesh\0")) {
                if (choice == 0) { settings.arena.spriteOverrides.erase(*object.id); }
                else { settings.arena.spriteOverrides.insert_or_assign(*object.id, choice == 1); }
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    ImGui::Checkbox("Collision and trigger bounds", &settings.arena.collisionGuides);
    ImGui::Checkbox("Contact shadows", &settings.arena.shadows);
    if (settings.arena.shadows) {
        ImGui::SliderFloat("Shadow size", &settings.arena.shadowSize, 0.35F, 2);
        ImGui::SliderFloat("Shadow opacity", &settings.arena.shadowOpacity, 0, 0.9F);
    }
    if (ImGui::Button("Spawn enemy (development)")) { input.requestSpawn(); }
    if (ImGui::TreeNode("Simulation events")) {
        constexpr const char* events[]{"Crystal", "Health", "Melee", "Projectile", "Damage", "Death", "Switch", "Gate opened", "Checkpoint", "Respawn"};
        for (const auto& event : arena.recentEvents()) {
            ImGui::Text("#%llu %s", static_cast<unsigned long long>(event.id), events[static_cast<unsigned>(event.type)]);
        }
        ImGui::TreePop();
    }
    input.bindingPanel();
}

}  // namespace mrr
