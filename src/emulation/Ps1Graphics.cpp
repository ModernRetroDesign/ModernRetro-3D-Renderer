#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include "AresBridge.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>

namespace mrr {
namespace {
std::uint32_t word(std::span<const std::byte> bytes,unsigned index){
    const auto at=index*4;
    return std::to_integer<unsigned>(bytes[at])|std::to_integer<unsigned>(bytes[at+1])<<8|
        std::to_integer<unsigned>(bytes[at+2])<<16|std::to_integer<unsigned>(bytes[at+3])<<24;
}
float signedWord(std::uint32_t value){return static_cast<float>(std::bit_cast<std::int32_t>(value));}
float fixed(std::span<const std::byte> bytes,unsigned index,float scale=256){return signedWord(word(bytes,index))/scale;}
Vec3 vector(std::span<const std::byte> bytes,unsigned index,float scale=256){return {fixed(bytes,index,scale),fixed(bytes,index+1,scale),fixed(bytes,index+2,scale)};}
bool read(const IEmulatorBackend& core,std::string_view region,std::span<std::byte> bytes,unsigned offset=0){
    return std::holds_alternative<std::monostate>(core.readMemory(region,offset,bytes));
}
float length(Vec3 v){return std::sqrt(dot(v,v));}
Vec3 normalize(Vec3 v){return normalized(v,{0,1,0});}
float linear(float v){return v<=.04045F?v/12.92F:std::pow((v+.055F)/1.055F,2.4F);}
Vec3 linear(Vec3 v){return {linear(v.x),linear(v.y),linear(v.z)};}
std::string signature(std::span<const std::byte> bytes){
    std::uint64_t hash=14695981039346656037ULL;
    for(const auto b:bytes) hash=(hash^std::to_integer<unsigned>(b))*1099511628211ULL;
    return std::to_string(hash);
}
Vec2 screen(std::uint32_t value){return {float(std::int16_t(value)),float(std::int16_t(value>>16))};}
Vec3 inputVector(const Ps1GteObservation& g){return {float(std::int16_t(g.dataBefore[0]))/32,
    float(std::int16_t(g.dataBefore[0]>>16))/32,float(std::int16_t(g.dataBefore[1]))/32};}
struct VramWrite {unsigned end{},x{},y{},width{},height{};};
bool auditWords(std::span<const std::uint32_t> words,unsigned& unsupported,std::vector<VramWrite>& writes){
    for(unsigned at=0;at<words.size();){
        const auto op=words[at]>>24;unsigned count=1;
        if(op==2)count=3;
        else if(op>=0x20&&op<0x40){const auto vertices=(op&8)?4:3;count=1+vertices*(1+((op&4)?1:0)+((op&16)?1:0))-((op&16)?1:0);}
        else if(op>=0x40&&op<0x60){
            count=(op&16)?4:3;
            if(op&8){count=2;while(at+count<words.size()&&(words[at+count]&0xf000f000)!=0x50005000)++count;++count;}
        } else if(op>=0x60&&op<0x80)count=((op&0x18)?2:3)+((op&4)?1:0);
        else if(op>=0x80&&op<0xa0){count=4;++unsupported;}
        else if(op>=0xa0&&op<0xc0){
            if(words.size()-at<3)return false;
            const auto size=words[at+2],width=((size&65535)-1&1023)+1,height=((size>>16)-1&511)+1;
            count=3+(width*height+1)/2;
            writes.push_back({at+count,words[at+1]&1023,words[at+1]>>16&511,width,height});
        } else if(op>=0xc0&&op<0xe0){count=3;++unsupported;}
        else if(op!=0&&op!=1&&op!=0x1f&&(op<0xe1||op>0xe6)){++unsupported;return false;}
        if(count>words.size()-at)return false;at+=count;
    }return true;
}
bool unresolvedTexture(const SourcePrimitive& p,std::span<const VramWrite> writes){
    const auto depth=p.nativeState[11],x=p.nativeState[12],y=p.nativeState[13];
    if(depth>2||(x<320&&y<240))return true; // Display feedback is not reconstructed.
    unsigned minU=255,minV=255,maxU=0,maxV=0;
    for(unsigned i=0;i<p.vertexCount;++i){minU=std::min(minU,unsigned(p.uv[i].x));maxU=std::max(maxU,unsigned(p.uv[i].x));minV=std::min(minV,unsigned(p.uv[i].y));maxV=std::max(maxV,unsigned(p.uv[i].y));}
    if(p.kind==SourcePrimitiveKind::rectangle){maxU=std::min(255U,minU+p.width-1);maxV=std::min(255U,minV+p.height-1);}
    unsigned lowU=255,highU=0,lowV=255,highV=0;
    for(unsigned u=minU;u<=maxU;++u){const auto a=(u&p.nativeState[16])|p.nativeState[18];lowU=std::min(lowU,a);highU=std::max(highU,a);}
    for(unsigned v=minV;v<=maxV;++v){const auto a=(v&p.nativeState[17])|p.nativeState[19];lowV=std::min(lowV,a);highV=std::max(highV,a);}
    const auto intersects=[](unsigned ax,unsigned ay,unsigned aw,unsigned ah,const VramWrite& w){
        if(ax+aw>1024||ay+ah>512||w.x+w.width>1024||w.y+w.height>512)return true;
        return ax<w.x+w.width&&w.x<ax+aw&&ay<w.y+w.height&&w.y<ay+ah;
    };
    for(const auto& w:writes)if(w.end>p.commandWord&&
        (intersects(x+(lowU>>(2-depth)),y+lowV,(highU>>(2-depth))-(lowU>>(2-depth))+1,highV-lowV+1,w)||
         (depth<2&&intersects(p.nativeState[14],p.nativeState[15],depth?256:16,1,w))))return true;
    return false;
}
}

std::optional<Ps1Capture> readPs1Capture(const IEmulatorBackend& core){
    if(core.systemInformation().systemId!="ps1") return {};
    std::array<std::byte,32> state{};
    if(!read(core,"ps1-capture-state",state)||word(state,0)!=1||word(state,7)!=1||!word(state,1)) return {};
    const auto draws=word(state,2),transforms=word(state,3),words=word(state,4),links=word(state,5);
    if(draws>MRR_PS1_DRAW_LIMIT||transforms>MRR_PS1_GTE_LIMIT||words>16384||links>MRR_PS1_DMA_LIMIT) return {};
    Ps1Capture capture;capture.serial=word(state,1);capture.dropped=word(state,6);
    std::vector<std::byte> gpu(draws*256),gte(transforms*528),gp0(words*4),dma(links*8);
    capture.vram.resize(1024*512*2);
    if(!read(core,"ps1-gpu",gpu)||!read(core,"ps1-gte",gte)||!read(core,"ps1-gp0",gp0)||
        !read(core,"ps1-dma",dma)||!read(core,"vram",capture.vram)) return {};
    for(unsigned i=0;i<draws;++i){
        const auto data=std::span(gpu).subspan(i*256,256);SourcePrimitive p;
        p.opcode=word(data,0);p.order=i;p.transformCount=word(data,1);p.commandWord=word(data,2);
        for(unsigned j=0;j<20;++j)p.nativeState[j]=word(data,j);
        p.vertexCount=word(data,20);p.width=word(data,21);p.height=word(data,22);
        if(!p.vertexCount||p.vertexCount>4||p.opcode>0x7f||(p.opcode!=2&&p.opcode<0x20)) return {};
        if(p.transformCount>MRR_PS1_GTE_LIMIT||p.commandWord>words||p.nativeState[12]>960||p.nativeState[13]>256||
            p.nativeState[14]>1008||p.nativeState[15]>511||p.nativeState[18]>248||p.nativeState[19]>248)return {};
        p.kind=p.opcode==2?SourcePrimitiveKind::fill:p.opcode<0x40?(p.vertexCount==4?SourcePrimitiveKind::quad:SourcePrimitiveKind::triangle):
            p.opcode<0x60?SourcePrimitiveKind::line:SourcePrimitiveKind::rectangle;
        p.textured=(p.opcode&4)&&p.opcode>=0x20&&p.opcode<0x40 || (p.opcode&4)&&p.opcode>=0x60;
        p.shaded=p.opcode>=0x30&&p.opcode<0x60&&(p.opcode&0x10);
        p.semiTransparent=p.opcode>=0x20&&(p.opcode&2);p.rawTexture=p.textured&&(p.opcode&1);
        const auto offset=[](unsigned x){return float(std::int32_t(x<<21)>>21);};
        for(unsigned j=0;j<p.vertexCount;++j){
            const auto at=24+j*8,color=word(data,at+2);
            if(p.textured&&(word(data,at+3)>255||word(data,at+4)>255))return {};
            p.positions[j]={signedWord(word(data,at)),signedWord(word(data,at+1))};
            if(p.kind!=SourcePrimitiveKind::fill){p.positions[j].x+=offset(p.nativeState[9]);p.positions[j].y+=offset(p.nativeState[10]);}
            p.colors[j]={float(color&255)/255,float(color>>8&255)/255,float(color>>16&255)/255};
            p.uv[j]={float(word(data,at+3)),float(word(data,at+4))};
        }
        capture.primitives.push_back(std::move(p));
    }
    for(unsigned i=0;i<transforms;++i){
        const auto data=std::span(gte).subspan(i*528,528);Ps1GteObservation g;
        g.instruction=word(data,0);g.pc=word(data,1);g.sequence=word(data,2);g.submittedPrimitives=word(data,3);
        for(unsigned j=0;j<32;++j){g.controlBefore[j]=word(data,4+j);g.dataBefore[j]=word(data,36+j);
            g.controlAfter[j]=word(data,68+j);g.dataAfter[j]=word(data,100+j);}
        capture.transforms.push_back(g);
    }
    for(unsigned i=0;i<words;++i)capture.gp0.push_back(word(gp0,i));
    for(unsigned i=0;i<links;++i)capture.dmaLinks.push_back({word(dma,i*2),word(dma,i*2+1)});
    return capture;
}

std::optional<Ps1Texture> decodePs1Texture(std::span<const std::byte> vram,const SourcePrimitive& p,bool wholePage){
    if(vram.size()!=1024*512*2||!p.textured||!p.vertexCount||p.vertexCount>4||p.nativeState[11]>2||
        (p.kind==SourcePrimitiveKind::rectangle&&(!p.width||!p.height))) return {};
    unsigned minU=255,minV=255,maxU=0,maxV=0;
    for(unsigned i=0;i<p.vertexCount;++i){
        if(!std::isfinite(p.uv[i].x)||!std::isfinite(p.uv[i].y)||p.uv[i].x<0||p.uv[i].x>255||p.uv[i].y<0||p.uv[i].y>255) return {};
        minU=std::min(minU,unsigned(p.uv[i].x));maxU=std::max(maxU,unsigned(p.uv[i].x));
        minV=std::min(minV,unsigned(p.uv[i].y));maxV=std::max(maxV,unsigned(p.uv[i].y));
    }
    if(p.kind==SourcePrimitiveKind::rectangle){maxU=std::min(255U,minU+p.width-1);maxV=std::min(255U,minV+p.height-1);}
    if(wholePage){minU=minV=0;maxU=maxV=255;}
    Ps1Texture out;out.minimumUV={float(minU),float(minV)};
    out.image={maxU-minU+1,maxV-minV+1,{}};out.image.rgba.resize(out.image.width*out.image.height*4);
    const auto pixel=[&](unsigned x,unsigned y){const auto at=((y&511)*1024+(x&1023))*2;
        return std::to_integer<unsigned>(vram[at])|std::to_integer<unsigned>(vram[at+1])<<8;};
    for(unsigned y=0;y<out.image.height;++y)for(unsigned x=0;x<out.image.width;++x){
        const auto u=((x+minU)&p.nativeState[16])|p.nativeState[18],v=((y+minV)&p.nativeState[17])|p.nativeState[19];
        const auto depth=p.nativeState[11];unsigned color;
        if(depth==2)color=pixel(p.nativeState[12]+u,p.nativeState[13]+v);
        else {
            const auto packed=pixel(p.nativeState[12]+(u>>(depth==0?2:1)),p.nativeState[13]+v);
            const auto index=depth==0?(packed>>((u&3)*4)&15):(packed>>((u&1)*8)&255);
            color=pixel(p.nativeState[14]+index,p.nativeState[15]);
        }
        const auto at=(y*out.image.width+x)*4;
        for(unsigned j=0;j<3;++j){const auto c=color>>(j*5)&31;out.image.rgba[at+j]=std::uint8_t((c<<3)|(c>>2));}
        out.image.rgba[at+3]=color?255:0;out.semiTransparent|=(color&0x8000)!=0;
    }
    return out;
}

std::span<const Graphics3DCapability> Ps1GraphicsExtractor::capabilities() const noexcept {
    static constexpr std::array caps{
        Graphics3DCapability{"GP0 screen polygons, quads, rectangles and lines",GraphicsConfidence::verified,GraphicsProvenance::commandStream},
        Graphics3DCapability{"4/8-bit CLUT and 15-bit direct textures",GraphicsConfidence::verified,GraphicsProvenance::directMemory},
        Graphics3DCapability{"RTPS/RTPT input/output registers",GraphicsConfidence::verified,GraphicsProvenance::commandStream},
        Graphics3DCapability{"MRR PS1 metadata-assisted world and camera",GraphicsConfidence::verified,GraphicsProvenance::knownHomebrewDebug},
        Graphics3DCapability{"Exact PS1 blend arithmetic and affine rasterization in Vulkan",GraphicsConfidence::unsupported,GraphicsProvenance::unavailable},
        Graphics3DCapability{"Arbitrary world/camera recovery; framebuffer feedback",GraphicsConfidence::unsupported,GraphicsProvenance::unavailable}};
    return caps;
}

std::shared_ptr<const Graphics3DFrame> Ps1GraphicsExtractor::extract(const IEmulatorBackend& core) const {
    auto frame=std::make_shared<Graphics3DFrame>();frame->protocol="PS1 GP0 / GTE";
    if(const auto n=core.frameNumber();std::holds_alternative<std::uint64_t>(n))frame->sourceFrame=std::get<std::uint64_t>(n);
    const auto capture=readPs1Capture(core);
    frame->reason="No completed PS1 capture; native video remains available";
    if(!capture)return frame;
    const auto* cartridge=dynamic_cast<const ICartridgeBackend*>(&core);
    const auto context=cartridge&&cartridge->cartridge()?cartridge->cartridge()->sha256:
        "unidentified/"+std::to_string(frame->sourceFrame);
    if(sourceBackend_!=&core || sourceContext_!=context) {
        projectionAssociator_.clear();sourceBackend_=&core;sourceContext_=context;
    }
    // The recognized original fixture already has independently verified world
    // associations below. Avoid duplicating its full geometry in recordings.
    if(frame->sourceFrame && context!=ps1DemoDigest)
        frame->sourceProjection=projectionAssociator_.observe(frame->sourceFrame,context,*capture);
    frame->confidence=GraphicsConfidence::partial;frame->primitives=capture->primitives;frame->dropped=capture->dropped;
    frame->nativeWords=unsigned(capture->gp0.size());
    std::vector<VramWrite> writes;
    const bool completeCommands=auditWords(capture->gp0,frame->unsupportedCommands,writes);
    frame->commandStreamComplete=completeCommands;
    const bool wholePage=context!=ps1DemoDigest;
    std::map<std::array<unsigned,9>,std::string> pageIdentities;
    const auto textureStart=std::chrono::steady_clock::now();
    for(auto& p:frame->primitives){
        if(p.kind==SourcePrimitiveKind::triangle||p.kind==SourcePrimitiveKind::quad){
            frame->nativeTriangles+=p.vertexCount-2;if(p.textured)frame->nativeTexturedTriangles+=p.vertexCount-2;
            frame->raster.push_back({CoordinateSpace::screen,GraphicsProvenance::commandStream,{p.positions[0],p.positions[1],p.positions[2]},p.opcode,p.commandWord,false,p.textured,p.shaded});
            if(p.vertexCount==4)frame->raster.push_back({CoordinateSpace::screen,GraphicsProvenance::commandStream,{p.positions[1],p.positions[2],p.positions[3]},p.opcode,p.commandWord,false,p.textured,p.shaded});
        }
        if(!p.textured)continue;
        if(unresolvedTexture(p,writes)){++frame->unsupportedTextures;continue;}
        std::array<unsigned,9> page{};std::copy_n(p.nativeState.begin()+11,9,page.begin());
        if(wholePage) {
            if(const auto found=pageIdentities.find(page);found!=pageIdentities.end())p.pageTexture=found->second;
            else if(pageIdentities.size()<16)if(const auto full=decodePs1Texture(capture->vram,p,true)) {
                p.pageTexture="ps1/page/"+signature(std::as_bytes(std::span(full->image.rgba)));
                pageIdentities.emplace(page,p.pageTexture);
                if(std::ranges::none_of(frame->sourcePages,[&](const auto& t){return t.identity==p.pageTexture;}))
                    frame->sourcePages.push_back({p.pageTexture,full->image});
            }
        }
        const auto texture=decodePs1Texture(capture->vram,p);
        if(!texture){++frame->unsupportedTextures;continue;}
        p.texture="ps1/"+signature(std::as_bytes(std::span(texture->image.rgba)))+"/"+std::to_string(texture->image.width)+"x"+std::to_string(texture->image.height);
        if(frame->textures.size()>=16&&std::ranges::none_of(frame->textures,[&](const auto& t){return t.identity==p.texture;})){
            p.texture.clear();++frame->unsupportedTextures;continue;
        }
        if(!textureCache_.contains(p.texture))textureCache_.emplace(p.texture,texture->image);
        if(std::ranges::none_of(frame->textures,[&](const auto& t){return t.identity==p.texture;}))frame->textures.push_back({p.texture,textureCache_.at(p.texture)});
    }
    if(textureCache_.size()>16)std::erase_if(textureCache_,[&](const auto& t){return std::ranges::none_of(frame->textures,[&](const auto& used){return used.identity==t.first;});});
    frame->textureMilliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-textureStart).count();
    frame->reason="Captured GPU primitives are screen space; no verified homebrew world contract";
    if(!cartridge||!cartridge->cartridge()||cartridge->cartridge()->sha256!=ps1DemoDigest)return frame;
    if(!completeCommands||frame->unsupportedCommands){frame->reason="Unrecognized, truncated or unsupported raw GP0 transfer";return frame;}
    std::array<std::byte,4096> task{};std::array<std::byte,1024> telemetry{};
    if(!read(core,"cpu-ram",task,0x4000)||!read(core,"cpu-ram",telemetry,0x1000)||word(task,0)!=0x3153524d||word(task,1)!=1||
        !word(task,2)||word(task,2)!=word(telemetry,10)||word(task,2)!=word(telemetry,2)||word(task,3)!=10||capture->transforms.size()!=81||frame->dropped)return frame;
    frame->gameFrame=word(task,2);const auto& transforms=capture->transforms;
    for(unsigned i=0;i<80;++i){
        const auto& g=transforms[i];
        if((g.instruction&0x3ffffff)!=0x2180001||g.sequence!=i) {frame->reason="Unexpected GTE operation/sequence";return frame;}
        const auto expected=vector(task,32+(i/8)*64+16+(i%8)*3);
        frame->worldError=std::max(frame->worldError,length(inputVector(g)-expected));
        for(unsigned j=0;j<8;++j)if(g.controlBefore[j]!=transforms[0].controlBefore[j]){frame->reason="GTE view changed inside a rigid fixture frame";return frame;}
    }
    if(frame->worldError>.055F){frame->reason="GTE world inputs disagree with independent metadata";return frame;}
    const auto& controls=transforms[0].controlBefore;
    const std::array<float,9> matrix{float(std::int16_t(controls[0]))/4096,float(std::int16_t(controls[0]>>16))/4096,
        float(std::int16_t(controls[1]))/4096,float(std::int16_t(controls[1]>>16))/4096,float(std::int16_t(controls[2]))/4096,
        float(std::int16_t(controls[2]>>16))/4096,float(std::int16_t(controls[3]))/4096,float(std::int16_t(controls[3]>>16))/4096,float(std::int16_t(controls[4]))/4096};
    const Vec3 r{matrix[0],matrix[1],matrix[2]},down{matrix[3],matrix[4],matrix[5]},f{matrix[6],matrix[7],matrix[8]};
    const auto determinant=dot(r,cross(down,f));
    if(std::abs(determinant)<.9F||controls[24]!=(160U<<16)||controls[25]!=(120U<<16)||controls[26]!=240){frame->reason="Unsupported GTE camera/projection";return frame;}
    const Vec3 translation{signedWord(controls[5])/32,signedWord(controls[6])/32,signedWord(controls[7])/32};
    CameraState camera;camera.eye=(cross(down,f)*(-translation.x)+cross(f,r)*(-translation.y)+cross(r,down)*(-translation.z))*(1/determinant);
    camera.up=down*-1;camera.target=camera.eye+f;camera.verticalFov=2*std::atan(.5F);
    camera.nearPlane=.25F;camera.farPlane=100;
    const auto independentEye=vector(telemetry,16),independentTarget=vector(telemetry,19);
    if(length(camera.eye-independentEye)>.07F||length(normalize(independentTarget-independentEye)-normalize(f))>.01F){frame->reason="Captured GTE camera disagrees with independent telemetry";return frame;}
    frame->camera=camera;frame->cameraProvenance=GraphicsProvenance::knownHomebrewDebug;
    frame->clip=clipFromWorld(camera,4.F/3);frame->view={r.x,-down.x,-f.x,0,r.y,-down.y,-f.y,0,r.z,-down.z,-f.z,0,translation.x,-translation.y,-translation.z,1};
    auto projectionCamera=camera;projectionCamera.eye={};projectionCamera.target={0,0,-1};projectionCamera.up={0,1,0};
    frame->projection=clipFromWorld(projectionCamera,4.F/3);
    const auto count=word(telemetry,5);
    if(count>120||capture->dmaLinks.size()!=count||frame->primitives.size()<count+1){frame->reason="DMA primitive/frame association differs";return frame;}
    frame->draws.resize(10);
    for(unsigned i=0;i<10;++i){
        const auto at=32+i*64;auto& draw=frame->draws[i];draw.source=i+1;draw.provenance=GraphicsProvenance::knownHomebrewDebug;
        draw.visible=word(task,at+10)!=0;draw.model.position=vector(task,at+2);draw.model.scale={1,1,1};
        const auto basis=inputVector(transforms[i*8+1])-inputVector(transforms[i*8]);
        draw.model.rotation.y=std::atan2(-basis.z,basis.x);
        draw.bounds={inputVector(transforms[i*8]),inputVector(transforms[i*8])};
        for(unsigned j=0;j<8;++j){const auto v=inputVector(transforms[i*8+j]);
            draw.bounds.min={std::min(draw.bounds.min.x,v.x),std::min(draw.bounds.min.y,v.y),std::min(draw.bounds.min.z,v.z)};
            draw.bounds.max={std::max(draw.bounds.max.x,v.x),std::max(draw.bounds.max.y,v.y),std::max(draw.bounds.max.z,v.z)};}
        draw.material.color={1,1,1};draw.material.lighting=0;draw.material.alpha=Material::Alpha::mask;
        draw.colorProvenance=draw.uvProvenance=GraphicsProvenance::commandStream;
    }
    for(unsigned i=0;i<count;++i){
        const auto object=word(task,800+i);const auto& p=frame->primitives[i+1];
        if(object<1||object>10||p.vertexCount!=3||p.transformCount!=80||p.semiTransparent||
            (p.opcode!=0x20&&p.opcode!=0x25)){frame->reason="Unsupported world GPU packet";frame->draws.clear();return frame;}
        auto& draw=frame->draws[object-1];std::array<Vec3,3> vertices{};
        for(unsigned j=0;j<3;++j){
            unsigned match=8;
            for(unsigned k=0;k<8;++k){const auto projected=screen(transforms[(object-1)*8+k].dataAfter[14]);
                if(projected.x==p.positions[j].x&&projected.y==p.positions[j].y){if(match!=8){frame->reason="Ambiguous GPU/GTE vertex association";frame->draws.clear();return frame;}match=k;}}
            if(match==8){frame->reason="GPU screen vertex does not match actual GTE output";frame->draws.clear();return frame;}
            vertices[j]=inputVector(transforms[(object-1)*8+match]);
        }
        const auto normal=normalize(cross(vertices[1]-vertices[0],vertices[2]-vertices[0]));
        if(p.textured){if(p.texture.empty()){frame->reason="Required world texture unavailable";frame->draws.clear();return frame;}draw.texture=p.texture;}
        const auto sn=std::sin(draw.model.rotation.y),cs=std::cos(draw.model.rotation.y);
        const auto local=[&](Vec3 v){return Vec3{v.x*cs-v.z*sn,v.y,v.x*sn+v.z*cs};};
        GeometryDraw source=draw;source.mesh={};
        for(unsigned j=0;j<3;++j){draw.mesh.indices.push_back(std::uint16_t(draw.mesh.vertices.size()));
            draw.mesh.vertices.push_back({local(vertices[j]-draw.model.position),local(normal),{(p.uv[j].x+.5F)/8,(p.uv[j].y+.5F)/8},p.rawTexture?Vec3{1,1,1}:linear(p.colors[j])});
            source.mesh.indices.push_back(std::uint16_t(j));source.mesh.vertices.push_back(draw.mesh.vertices.back());}
        source.geometry="ps1/source-order/"+signature(std::as_bytes(std::span(source.mesh.vertices)))+"/"+source.texture;
        frame->sourceOrderDraws.push_back(std::move(source));
    }
    for(auto& draw:frame->draws){
        draw.geometry="ps1/gte/"+signature(std::as_bytes(std::span(draw.mesh.vertices)))+"/"+draw.texture;
        if(draw.mesh.vertices.empty())draw.visible=false;
    }
    frame->confidence=GraphicsConfidence::verified;frame->protocol="MRR-PS1-1 (metadata-assisted)";
    frame->reason="GPU vertices match actual GTE outputs; world inputs and camera agree with independent homebrew telemetry";
    return frame;
}
} // namespace mrr
