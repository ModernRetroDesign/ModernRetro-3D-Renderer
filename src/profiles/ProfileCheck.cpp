#include <ModernRetro3dRenderer/Profiles.hpp>

#include <iostream>

int main(int argc, char** argv) {
    if ((argc == 3 || argc == 5) && std::string_view(argv[1]) == "--validate-profile" &&
        (argc == 3 || std::string_view(argv[3]) == "--profiles")) {
        return mrr::profileValidationMain(argv[2], argc == 5 ? argv[4] : "");
    }
    std::cerr << "Usage: mrr_profile_check --validate-profile PATH [--profiles ROOT]\n";
    return 2;
}
