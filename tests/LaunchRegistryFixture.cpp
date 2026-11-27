// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/RemasterPackage.hpp>
#include <array>
#include <iostream>
int main(int argc, char **argv) {
    try {
        using namespace mrr::project;
        if (argc != 4)
            throw std::runtime_error(
                "Expected public profiles, original NES image, new private fixture root");
        const Path source = argv[1], rom = argv[2], root = argv[3];
        if (std::filesystem::exists(root))
            throw std::runtime_error("New fixture directory required");
        std::filesystem::create_directories(root);
        Document document;
        document.id = "m26-launch-original";
        document.name = "Original launch package";
        document.creator = "ModernRetro3dRenderer contributors";
        document.target = {"nes-ntsc",
                           "ares",
                           "v148",
                           "0aafd85789215e84e1e43415c07d4c88461b7899",
                           {fileSha256(rom, 64 * 1024 * 1024)}};
        auto session = Session::create(root / "authoring", document);
        for (const auto &component :
             std::array{Component{"game", "game", "games/signal-yard.json"},
                        Component{"visual", "visual", "visuals/signal-yard-modern.json"}}) {
            std::map<std::string, Rights> rights;
            for (const auto &file : componentDependencies(source, component, document.target))
                rights[file] = {"ModernRetro3dRenderer contributors",
                                "MIT",
                                "Original repository fixtures",
                                "Original bundled fixture assets",
                                {},
                                true,
                                true,
                                true};
            captureComponent(*session, source, component, rights);
        }
        session->save();
        const auto package = packageProjection(session->document());
        exportPackage(session->vault(), package, root / "package");
        std::filesystem::create_directories(root / "projects/installed-remasters");
        {
            Registry registry(root / "projects/installed-remasters");
            registry.install(root / "package", true);
            if (!registry.validate().ok())
                throw std::runtime_error("Installed fixture integrity failed");
        }
        session->close(Close::save);
        std::cout << "Prepared original exact-target installed launch package\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
