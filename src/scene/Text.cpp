// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Text.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace mrr {
namespace {
using Json=nlohmann::json;
float number(const Json& j,float lo,float hi){
    if(!j.is_number())throw std::runtime_error("Font metric must be numeric");auto v=j.get<double>();
    if(!std::isfinite(v)||v<lo||v>hi)throw std::runtime_error("Font metric outside budget");return float(v);
}
std::uint32_t codepoint(const Json& j){
    if(!j.is_number_integer()||j<0||j>0x10ffff||(j>=0xd800&&j<=0xdfff))throw std::runtime_error("Invalid Unicode codepoint");
    return j.get<std::uint32_t>();
}
Vec2 pair(const Json& j,float lo,float hi){if(!j.is_array()||j.size()!=2)throw std::runtime_error("Font metric requires a pair");return {number(j[0],lo,hi),number(j[1],lo,hi)};}
std::vector<std::uint32_t> utf8(std::string_view text,bool& valid){
    std::vector<std::uint32_t> out;
    for(std::size_t i=0;i<text.size();){
        const auto first=static_cast<unsigned char>(text[i++]);
        if(first<128){out.push_back(first);continue;}
        unsigned extra=first>=0xc2&&first<=0xdf?1:first>=0xe0&&first<=0xef?2:first>=0xf0&&first<=0xf4?3:0;
        if(!extra||i+extra>text.size()){valid=false;out.push_back(0xfffd);continue;}
        std::uint32_t cp=first&((1U<<(6-extra))-1);bool good=true;
        for(unsigned n=0;n<extra;++n){auto b=static_cast<unsigned char>(text[i+n]);if((b&0xc0)!=0x80){good=false;break;}cp=(cp<<6)|(b&63);}
        if(!good){valid=false;out.push_back(0xfffd);continue;}i+=extra;
        if(cp<(extra==1?0x80U:extra==2?0x800U:0x10000U)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)){valid=false;out.push_back(0xfffd);continue;}
        out.push_back(cp);
    }
    return out;
}
}
BitmapFont parseBitmapFont(std::string_view text,unsigned frames){
    if(text.size()>512*1024||!frames)throw std::runtime_error("Font metadata exceeds budget or has no atlas");
    auto j=Json::parse(text,[](int depth,Json::parse_event_t,Json&){if(depth>32)throw std::runtime_error("Font nesting exceeds budget");return true;});
    if(!j.is_object())throw std::runtime_error("Font metadata must be an object");
    for(auto& [k,v]:j.items()){(void)v;if(k!="lineHeight"&&k!="glyphs"&&k!="kerning"&&k!="missingGlyph")throw std::runtime_error("Unknown font property: "+k);}
    BitmapFont f;f.lineHeight=number(j.at("lineHeight"),1,4096);if(j.contains("missingGlyph"))f.missingGlyph=codepoint(j["missingGlyph"]);
    const auto& glyphs=j.at("glyphs");if(!glyphs.is_array()||glyphs.empty()||glyphs.size()>4096)throw std::runtime_error("Font glyph count exceeds budget");
    for(const auto& g:glyphs){
        for(auto& [k,v]:g.items()){(void)v;if(k!="codepoint"&&k!="frame"&&k!="advance"&&k!="bearing"&&k!="size")throw std::runtime_error("Unknown glyph property");}
        const auto& index=g.at("frame");if(!index.is_number_integer()||index<0||index>=frames)throw std::runtime_error("Font frame outside atlas");
        FontGlyph value{index.get<unsigned>(),number(g.at("advance"),.001F,4096),{},pair(g.at("size"),.001F,4096)};
        if(g.contains("bearing"))value.bearing=pair(g["bearing"],-4096,4096);
        if(!f.glyphs.emplace(codepoint(g.at("codepoint")),value).second)throw std::runtime_error("Duplicate font codepoint");
    }
    if(j.contains("kerning")){
        const auto& pairs=j["kerning"];if(!pairs.is_array()||pairs.size()>8192)throw std::runtime_error("Font kerning count exceeds budget");
        for(const auto& p:pairs){if(!p.is_array()||p.size()!=3)throw std::runtime_error("Kerning requires two codepoints and advance");
            auto key=std::pair{codepoint(p[0]),codepoint(p[1])};
            if(!f.glyphs.contains(key.first)||!f.glyphs.contains(key.second)||!f.kerning.emplace(key,number(p[2],-4096,4096)).second)throw std::runtime_error("Invalid or duplicate kerning pair");
        }
    }
    f.identity=fontFingerprint(f);return f;
}
std::uint64_t fontFingerprint(const BitmapFont& f)noexcept{
    std::uint64_t hash=14695981039346656037ULL;const auto add=[&](std::uint32_t v){for(unsigned i=0;i<4;++i){hash=(hash^(v&255))*1099511628211ULL;v>>=8;}};
    add(std::bit_cast<std::uint32_t>(f.lineHeight));add(f.missingGlyph);
    for(const auto& [cp,g]:f.glyphs){add(cp);add(g.frame);for(auto v:{g.advance,g.bearing.x,g.bearing.y,g.size.x,g.size.y})add(std::bit_cast<std::uint32_t>(v));}
    for(const auto& [pair,k]:f.kerning){add(pair.first);add(pair.second);add(std::bit_cast<std::uint32_t>(k));}return hash;
}
TextLayout layoutText(std::string_view text,std::span<const BitmapFont* const> fonts,float size,float width,TextAlign align,float spacing){
    if(text.size()>16384||fonts.empty()||fonts.size()>8||!std::isfinite(size)||size<=0||size>4096||
       !std::isfinite(width)||width<0||width>65536||!std::isfinite(spacing)||spacing<.5F||spacing>4)
        throw std::runtime_error("Text layout outside budget");
    for(auto f:fonts)if(!f||!std::isfinite(f->lineHeight)||f->lineHeight<=0)throw std::runtime_error("Invalid font face");
    TextLayout out;auto chars=utf8(text,out.validUtf8);if(chars.size()>4096)throw std::runtime_error("Text glyph budget exceeded");
    struct Selected{const FontGlyph* glyph{};unsigned font{};bool missing{},fallback{};};
    const auto select=[&](std::uint32_t cp){
        for(unsigned i=0;i<fonts.size();++i){auto it=fonts[i]->glyphs.find(cp);if(it!=fonts[i]->glyphs.end())return Selected{&it->second,i,false,i>0};}
        for(unsigned i=0;i<fonts.size();++i){auto it=fonts[i]->glyphs.find(fonts[i]->missingGlyph);if(it!=fonts[i]->glyphs.end())return Selected{&it->second,i,true,false};}
        return Selected{nullptr,0,true,false};
    };
    std::vector<unsigned> lineStart{0};std::vector<float> lineWidths;
    float x=0,y=0;std::uint32_t previous{};unsigned previousFont{};
    const auto newline=[&]{lineWidths.push_back(x);lineStart.push_back(unsigned(out.glyphs.size()));out.width=std::max(out.width,x);x=0;y+=size*spacing;previous=0;};
    for(std::size_t i=0;i<chars.size();++i){
        auto cp=chars[i];if(cp=='\r')continue;if(cp=='\n'){newline();continue;}
        if((cp>=0x590&&cp<=0xdff)||(cp>=0x300&&cp<=0x36f)||(cp>=0x200c&&cp<=0x200f))out.complexShapingRequired=true;
        auto selected=select(cp);auto scale=size/fonts[selected.font]->lineHeight;
        if(cp!=' '&&cp!='\t'&&(i==0||chars[i-1]==' '||chars[i-1]=='\n')&&width>0&&x>0){
            float word{};std::uint32_t prior{};unsigned priorFont{};
            for(auto n=i;n<chars.size()&&chars[n]!=' '&&chars[n]!='\n'&&chars[n]!='\t';++n){auto g=select(chars[n]);const auto factor=size/fonts[g.font]->lineHeight;
                if(prior&&priorFont==g.font){auto k=fonts[g.font]->kerning.find({prior,chars[n]});if(k!=fonts[g.font]->kerning.end())word+=k->second*factor;}
                word+=(g.glyph?g.glyph->advance:fonts[g.font]->lineHeight*.5F)*factor;prior=chars[n];priorFont=g.font;}
            if(word<=width&&x+word>width)newline();
        }
        float kern{};if(previous&&previousFont==selected.font){auto k=fonts[selected.font]->kerning.find({previous,cp});if(k!=fonts[selected.font]->kerning.end())kern=k->second*scale;}
        const auto advance=(selected.glyph?selected.glyph->advance:fonts[selected.font]->lineHeight*.5F)*scale*(cp=='\t'?4:1);
        if(width>0&&x>0&&x+kern+advance>width){newline();kern=0;}
        x+=kern;
        if(selected.glyph&&cp!=' '&&cp!='\t')out.glyphs.push_back({selected.font,selected.glyph->frame,cp,
            {x+selected.glyph->bearing.x*scale,y+selected.glyph->bearing.y*scale},
            {selected.glyph->size.x*scale,selected.glyph->size.y*scale}});
        out.missingGlyphs+=selected.missing;out.fallbackGlyphs+=selected.fallback;x+=advance;previous=cp;previousFont=selected.font;
    }
    lineWidths.push_back(x);out.width=std::max(out.width,x);out.lines=unsigned(lineWidths.size());out.height=out.lines*size*spacing;
    if(width>0&&align!=TextAlign::left){
        for(unsigned line=0;line<lineWidths.size();++line){const auto end=line+1<lineStart.size()?lineStart[line+1]:unsigned(out.glyphs.size());const auto offset=std::max(0.F,width-lineWidths[line])*(align==TextAlign::center?.5F:1);
            for(auto glyph=lineStart[line];glyph<end;++glyph)out.glyphs[glyph].position.x+=offset;}
    }
    return out;
}
std::shared_ptr<const TextLayout> TextLayoutCache::get(std::string key,const std::function<TextLayout()>& make){
    if(key.size()>32768)throw std::runtime_error("Text cache key exceeds budget");
    if(auto it=entries_.find(key);it!=entries_.end()){++hits_;it->second.used=++clock_;return it->second.layout;}
    auto result=std::make_shared<const TextLayout>(make());if(result->glyphs.size()>4096)throw std::runtime_error("Text cache entry exceeds budget");++misses_;
    while(!entries_.empty()&&(entries_.size()>=256||glyphs_+result->glyphs.size()>65536)){
        auto oldest=std::min_element(entries_.begin(),entries_.end(),[](const auto& a,const auto& b){return a.second.used<b.second.used;});glyphs_-=oldest->second.layout->glyphs.size();entries_.erase(oldest);++evictions_;
    }
    glyphs_+=result->glyphs.size();entries_.emplace(std::move(key),Entry{result,++clock_});return result;
}
void TextLayoutCache::clear()noexcept{entries_.clear();glyphs_=0;clock_=hits_=misses_=evictions_=0;}
TextCacheStatistics TextLayoutCache::statistics()const noexcept{return {hits_,misses_,evictions_,entries_.size(),glyphs_};}
} // namespace mrr
