// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace mrr {
TextureMipChain textureMipChain(const RgbaImage& image,bool linear){
    if(!image.width||!image.height||image.width>4096||image.height>4096||image.rgba.size()!=std::size_t(image.width)*image.height*4)throw std::runtime_error("Invalid mip image extent/bytes");
    TextureMipChain result{image.rgba,{{image.width,image.height,0}}};if(!image.mipmaps)return result;
    const auto decode=[&](double v){return linear?v:v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
    const auto encode=[&](double v){return linear?v:v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055;};
    while(result.levels.back().width>1||result.levels.back().height>1){
        const auto prior=result.levels.back();const unsigned w=std::max(1U,prior.width/2),h=std::max(1U,prior.height/2);const auto offset=result.bytes.size();result.bytes.resize(offset+std::size_t(w)*h*4);
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
            const double left=double(x)*prior.width/w,right=double(x+1)*prior.width/w,top=double(y)*prior.height/h,bottom=double(y+1)*prior.height/h;
            double alpha{},area{};std::array<double,3> color{};
            for(unsigned sy=unsigned(top);sy<unsigned(std::ceil(bottom));++sy)for(unsigned sx=unsigned(left);sx<unsigned(std::ceil(right));++sx){
                const double weight=(std::min(right,double(sx+1))-std::max(left,double(sx)))*(std::min(bottom,double(sy+1))-std::max(top,double(sy)));const auto at=prior.offset+(std::size_t(sy)*prior.width+sx)*4;const double a=result.bytes[at+3]/255.;alpha+=a*weight;area+=weight;
                for(unsigned c=0;c<3;++c)color[c]+=decode(result.bytes[at+c]/255.)*a*weight;
            }
            const auto at=offset+(std::size_t(y)*w+x)*4;for(unsigned c=0;c<3;++c)result.bytes[at+c]=std::uint8_t(std::clamp(std::round(encode(alpha?color[c]/alpha:0)*255),0.,255.));result.bytes[at+3]=std::uint8_t(std::clamp(std::round(alpha/area*255),0.,255.));
        }
        result.levels.push_back({w,h,offset});
    }return result;
}
} // namespace mrr
