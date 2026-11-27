// SPDX-License-Identifier: MIT
#pragma once
#include "ConsoleArt.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include <ModernRetro3dRenderer/RemasterPackage.hpp>

namespace mrr {
// A private, disposable set of presentation consumers. Pending consumers never
// observe or execute a native frame and never replace the currently live set.
struct ProjectPresentation {
    ProfileRuntime visual;
    ConsoleArt art;
    ConsoleEnvironment environment;
    ConsoleCinematic cinematic;
    ConsoleAudio audio;
    bool needsAudio{}, needsCinematic{}, needsEnvironment{}, presentationRequested{};
    ProjectPresentation(IRenderer &renderer, const project::Path &root, const SpriteAtlas *atlas,
                        TextureId texture, bool audioEnabled, const project::Document &document,
                        std::string_view content, std::string_view game)
        : visual(root, renderer, atlas, texture), art(renderer, root), environment(renderer, root),
          cinematic(renderer, root), audio(audioEnabled, root) {
        const auto &t = document.target;
        audio::Binding binding{t.system, t.backend, t.backendCommit, t.sha256.front()};
        audio.bind(binding, false);
        cinematic.bind(binding, false);
        environment.bind(binding);
        audio.cinematic(&cinematic);
        audio.environment(&environment);
        for (const auto &c : document.components)
            if (c.enabled) {
                const auto file = project::confined(root, c.document);
                if (c.kind == "visual" || c.kind == "ui" || c.kind == "character" || c.kind == "material") {
                    const auto id = project::Json::parse(project::readFile(file, 4 * 1024 * 1024))
                                        .at("id")
                                        .get<std::string>();
                    if (!visual.activate(id, t.backend, content, t.sha256.front(), game))
                        throw std::runtime_error(visual.message());
                    presentationRequested = true;
                } else if (c.kind == "audio") {
                    needsAudio = true;
                    presentationRequested = true;
                    audio.load(file);
                } else if (c.kind == "cinematic") {
                    needsCinematic = true;
                    presentationRequested = true;
                    cinematic.load(file);
                } else if (c.kind == "environment") {
                    needsEnvironment = true;
                    presentationRequested = true;
                    environment.load(file);
                } else if (c.kind == "art") {
                    presentationRequested = true;
                    art.loadStyle(file);
                }
            }
    }
    bool ready() {
        art.poll(&visual);
        environment.poll();
        cinematic.poll();
        audio.poll();
        if (art.preparing() || environment.preparing() || cinematic.preparing() || audio.preparing())
            return false;
        if (needsAudio && !audio.profile())
            throw std::runtime_error("Candidate audio: " + audio.diagnostic());
        if (needsCinematic && !cinematic.profile())
            throw std::runtime_error("Candidate cinematic: " + cinematic.diagnostic());
        if (needsEnvironment && !environment.profile())
            throw std::runtime_error("Candidate environment: " + environment.diagnostic());
        if (art.failed())
            throw std::runtime_error("Candidate art: " + std::string(art.message()));
        return true;
    }
};
} // namespace mrr
