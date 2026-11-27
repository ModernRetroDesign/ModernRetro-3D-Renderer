// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <fstream>
#include <iostream>
int main(int argc,char **argv) {
    try {
        if(argc!=4||std::string_view(argv[1])!="--original-demo") {
            std::cerr<<"Usage: mrr_character_bake --original-demo <original-fixture-directory> <output-directory>\n";return 2;
        }
        const auto read=[](const std::filesystem::path &p){if(!std::filesystem::is_regular_file(p)||std::filesystem::file_size(p)>8*1024*1024)throw std::runtime_error("Fixture missing or exceeds budget");std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Fixture unavailable");return std::string(std::istreambuf_iterator<char>(f),{});};
        const auto input=std::filesystem::weakly_canonical(argv[2]);const std::filesystem::path output=argv[3];
        auto model=mrr::character::readSkeletalGltf(read(input/"robot.gltf"),[&](auto uri){
            const auto buffer=std::filesystem::weakly_canonical(input/std::string(uri));const auto relative=buffer.lexically_relative(input);
            if(relative.empty()||*relative.begin()=="..")throw std::runtime_error("Fixture buffer link escapes its directory");return read(buffer);
        });
        for(auto &c:model.clips)c.loop=c.name=="idle"||c.name=="walk"||c.name=="run"||c.name=="fall";
        auto source=mrr::reconstruction::skeletalModel(model,"articulated-robot","ModernRetro3dRenderer contributors","MIT","original articulated robot fixture",16,{"idle","walk","attack","jump"});
        for(unsigned directions:{4,8,16}) {
            mrr::reconstruction::BakeSettings s;s.directions=directions;s.resolution=32;s.frames=4;s.pixels=mrr::reconstruction::pixelPreset("8bit");s.shadingBands=4;
            auto baked=mrr::reconstruction::bakeSprites(source,s);
            mrr::reconstruction::exportSprites(output,"robot-"+std::to_string(directions),baked);
            std::cout<<directions<<" directions, "<<baked.image.width<<"x"<<baked.image.height<<", "<<baked.milliseconds<<" ms, digest "<<baked.digest<<"\n";
        }
    } catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 1;}
}
