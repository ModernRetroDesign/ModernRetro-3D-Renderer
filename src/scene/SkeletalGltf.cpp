// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Character.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <bit>
#include <cmath>
#include <cstring>
namespace mrr::character {
namespace {
using Json=nlohmann::json;
using analysis::detail::demand;
unsigned u32(const Json &j) { return analysis::detail::u32(j); }
std::uint32_t word(std::string_view bytes,std::size_t p) {
    demand(p<=bytes.size()&&bytes.size()-p>=4,"Truncated GLB word");
    std::uint32_t v{}; for(unsigned i=0;i<4;++i) v|=std::uint32_t(static_cast<unsigned char>(bytes[p+i]))<<(8*i);return v;
}
void extensions(const Json &j) {
    if(j.is_object()) for(auto it=j.begin();it!=j.end();++it) {
        demand(it.key()!="extensions"||it.value().empty(),"glTF extensions are unsupported by skeletal import");extensions(it.value());
    } else if(j.is_array()) for(auto &v:j) extensions(v);
}
struct Access {
    std::size_t buffer{},offset{},stride{},count{},components{},width{}; unsigned type{}; bool normalized{};
};
class Reader {
  public:
    Json j; std::vector<std::string> buffers;
    Access access(unsigned index,const char *shape) const {
        const auto &a=j.at("accessors").at(index);
        demand(a.at("type")==shape&&!a.contains("sparse"),"Unsupported skeletal glTF accessor shape/sparse data");
        const auto &v=j.at("bufferViews").at(u32(a.at("bufferView")));
        const auto type=u32(a.at("componentType"));
        const std::size_t width=type==5126||type==5125?4:type==5123?2:type==5121?1:0;
        demand(width>0,"Unsupported skeletal component type");
        const std::string_view s=shape;
        const std::size_t n=s=="MAT4"?16:s=="VEC4"?4:s=="VEC3"?3:s=="VEC2"?2:1;
        const auto bi=u32(v.at("buffer"));demand(bi<buffers.size(),"Unknown buffer");
        const auto length=analysis::detail::unsignedValue(v.at("byteLength"));
        const auto vo=v.contains("byteOffset")?analysis::detail::unsignedValue(v.at("byteOffset")):0;
        const auto ao=a.contains("byteOffset")?analysis::detail::unsignedValue(a.at("byteOffset")):0;
        const auto stride=v.contains("byteStride")?analysis::detail::unsignedValue(v.at("byteStride")):width*n;
        const auto count=analysis::detail::unsignedValue(a.at("count"));
        demand(count>0&&count<=24576&&stride>=width*n&&stride<=256&&stride%width==0&&
            vo<=buffers[bi].size()&&length<=buffers[bi].size()-vo&&ao<=length&&ao%width==0&&vo%width==0&&
            (count-1)<=length/stride&&(count-1)*stride<=length-ao&&width*n<=length-ao-(count-1)*stride,
            "Skeletal accessor exceeds its buffer view/budget");
        const bool normalized=a.value("normalized",false);
        demand(!normalized||type==5121||type==5123,"Invalid normalized accessor component type");
        return {bi,std::size_t(vo+ao),std::size_t(stride),std::size_t(count),n,width,type,normalized};
    }
    float number(const Access &a,std::size_t i,unsigned c=0) const {
        const auto p=a.offset+i*a.stride+c*a.width; std::uint32_t bits{};
        for(unsigned k=0;k<a.width;++k) bits|=std::uint32_t(static_cast<unsigned char>(buffers[a.buffer][p+k]))<<(8*k);
        float f=a.type==5126?std::bit_cast<float>(bits):float(bits);
        if(a.normalized) f/=a.type==5121?255.F:65535.F;
        demand(std::isfinite(f)&&std::abs(f)<1e8F,"Invalid skeletal accessor value"); return f;
    }
    unsigned integer(const Access &a,std::size_t i,unsigned c=0) const {
        demand(a.type!=5126&&!a.normalized,"Expected unnormalized integer accessor");
        const auto p=a.offset+i*a.stride+c*a.width;unsigned n{};
        for(unsigned k=0;k<a.width;++k)n|=unsigned(static_cast<unsigned char>(buffers[a.buffer][p+k]))<<(8*k);return n;
    }
};
LocalPose local(const Json &j) {
    LocalPose p;
    auto vec=[](const Json &a) { auto v=a.get<std::array<float,3>>();return Vec3{v[0],v[1],v[2]}; };
    if(j.contains("translation"))p.translation=vec(j.at("translation"));
    if(j.contains("scale"))p.scale=vec(j.at("scale"));
    if(j.contains("rotation")) { auto q=j.at("rotation").get<std::array<float,4>>();p.rotation={q[0],q[1],q[2],q[3]}; }
    if(j.contains("matrix")) {
        demand(!j.contains("translation")&&!j.contains("rotation")&&!j.contains("scale"),"Node matrix conflicts with TRS");
        auto m=j.at("matrix").get<Matrix>();for(float v:m)demand(std::isfinite(v),"Invalid node matrix");
        demand(std::abs(m[3])+std::abs(m[7])+std::abs(m[11])+std::abs(m[15]-1)<1e-5F,"Non-affine node matrix");
        Vec3 x{m[0],m[1],m[2]},y{m[4],m[5],m[6]},z{m[8],m[9],m[10]};
        p.scale={std::sqrt(dot(x,x)),std::sqrt(dot(y,y)),std::sqrt(dot(z,z))};
        demand(p.scale.x>1e-5F&&p.scale.y>1e-5F&&p.scale.z>1e-5F,"Singular node matrix");
        x=x*(1/p.scale.x);y=y*(1/p.scale.y);z=z*(1/p.scale.z);
        demand(std::abs(dot(x,y))+std::abs(dot(x,z))+std::abs(dot(y,z))<1e-4F&&dot(cross(x,y),z)>.999F,
               "Node matrix shear/reflection is unsupported");
        // Stable matrix-to-quaternion conversion for proper orthonormal rotations.
        float q[4]{};const float trace=x.x+y.y+z.z;
        if(trace>0) {float s=2*std::sqrt(trace+1);q[3]=s/4;q[0]=(y.z-z.y)/s;q[1]=(z.x-x.z)/s;q[2]=(x.y-y.x)/s;}
        else {const float r[3][3]={{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}};unsigned i=0;
            if(r[1][1]>r[i][i])i=1;if(r[2][2]>r[i][i])i=2;unsigned a=(i+1)%3,b=(i+2)%3;
            float s=2*std::sqrt(1+r[i][i]-r[a][a]-r[b][b]);q[i]=s/4;q[3]=(r[b][a]-r[a][b])/s;
            q[a]=(r[a][i]+r[i][a])/s;q[b]=(r[b][i]+r[i][b])/s;}
        p.rotation={q[0],q[1],q[2],q[3]};p.translation={m[12],m[13],m[14]};
    }
    static_cast<void>(matrix(p));return p;
}
Material material(const Json &j) {
    demand(!j.contains("normalTexture")&&!j.contains("occlusionTexture")&&!j.contains("emissiveTexture"),
           "Configure skeletal texture maps through visual material profiles");
    auto p=j.value("pbrMetallicRoughness",Json::object());
    demand(!p.contains("baseColorTexture")&&!p.contains("metallicRoughnessTexture"),"Configure skeletal texture maps through visual material profiles");
    auto c=p.value("baseColorFactor",std::array<float,4>{1,1,1,1});Material m{{c[0],c[1],c[2]}};
    m.opacity=c[3];m.metallic=p.value("metallicFactor",1.F);m.roughness=p.value("roughnessFactor",1.F);
    m.doubleSided=j.value("doubleSided",false);m.alphaCutoff=j.value("alphaCutoff",.5F);
    auto alpha=j.value("alphaMode",std::string("OPAQUE"));
    demand(alpha=="OPAQUE"||alpha=="MASK"||alpha=="BLEND","Invalid skeletal alpha mode");
    m.alpha=alpha=="MASK"?Material::Alpha::mask:alpha=="BLEND"?Material::Alpha::blend:Material::Alpha::opaque;
    auto e=j.value("emissiveFactor",std::array<float,3>{});m.emissiveColor={e[0],e[1],e[2]};
    m.emission=m.emissiveColor==Vec3{}?0.F:1.F;validateMaterial(m);return m;
}
}
SkeletalModel readSkeletalGltf(std::string_view source,const std::function<std::string(std::string_view)> &load) {
    demand(source.size()<=8*1024*1024,"Skeletal glTF/GLB file budget exceeded");
    std::string_view json=source,bin;
    if(source.size()>=4&&word(source,0)==0x46546c67) {
        demand(word(source,4)==2&&word(source,8)==source.size(),"Invalid GLB version/length");
        std::size_t p=12;bool first=true;
        while(p<source.size()) {
            auto n=word(source,p),type=word(source,p+4);p+=8;
            demand(n%4==0&&p<=source.size()&&n<=source.size()-p,"Invalid GLB chunk length");
            if(first) {demand(type==0x4e4f534a,"GLB must begin with JSON");json=source.substr(p,n);first=false;}
            else {demand(type==0x004e4942&&bin.empty(),"Unsupported/duplicate GLB chunk");bin=source.substr(p,n);}
            p+=n;
        }
        demand(!first,"GLB JSON is missing");
    }
    Reader r;r.j=analysis::detail::parseJson(json,2*1024*1024,400000);auto &j=r.j;
    demand(j.at("asset").at("version")=="2.0"&&j.value("extensionsRequired",Json::array()).empty(),"Expected glTF 2.0 without required extensions");
    extensions(j);
    demand(j.at("buffers").size()<=8&&j.at("bufferViews").size()<=2048&&j.at("accessors").size()<=2048,"glTF resource count exceeded");
    std::size_t total{};
    for(auto &b:j.at("buffers")) {
        const auto n=analysis::detail::unsignedValue(b.at("byteLength"));demand(n>0&&n<=4*1024*1024,"glTF buffer budget exceeded");
        std::string bytes;
        if(b.contains("uri")) {
            auto uri=b.at("uri").get<std::string>();demand(!uri.empty()&&uri.size()<241&&uri.find(':')==std::string::npos&&
                uri.find('%')==std::string::npos&&uri.find('\\')==std::string::npos&&uri.front()!='/',"Unsupported glTF buffer URI");
            for(auto &part:std::filesystem::path(uri)) demand(part!=".."&&part!=".","Escaping glTF buffer URI");
            bytes=load(uri);demand(bytes.size()==n,"External buffer length differs");
        } else {demand(r.buffers.empty()&&!bin.empty()&&bin.size()>=n&&bin.size()-n<=3,"Missing GLB binary buffer");bytes=bin.substr(0,std::size_t(n));}
        total+=bytes.size();demand(total<=8*1024*1024,"glTF total buffer budget exceeded");r.buffers.push_back(std::move(bytes));
    }
    SkeletalModel out;
    demand(j.at("nodes").size()>0&&j.at("nodes").size()<=256&&j.at("skins").size()==1,"Expected one skin and at most 256 nodes");
    demand(!j.contains("scenes")||(j.at("scenes").is_array()&&j.at("scenes").size()==1),"Skeletal import supports one scene");
    demand(!j.contains("scene")||(j.contains("scenes")&&u32(j.at("scene"))==0),"Invalid/unsupported default glTF scene");
    for(unsigned i=0;i<j.at("nodes").size();++i) {const auto &n=j.at("nodes")[i];out.nodes.push_back({n.value("name","node"+std::to_string(i)),-1,local(n)});}
    for(unsigned i=0;i<out.nodes.size();++i) for(auto &child:j.at("nodes")[i].value("children",Json::array())) {
        const auto c=u32(child);demand(c<out.nodes.size()&&out.nodes[c].parent<0,"Invalid/multiple node parent");out.nodes[c].parent=int(i);}
    static_cast<void>(globals(out,restPose(out)));
    std::set<unsigned> active;
    if(j.contains("scenes")) {
        std::function<void(unsigned)> visit=[&](unsigned node){demand(node<out.nodes.size(),"Unknown scene node");if(!active.insert(node).second)return;
            for(const auto &child:j.at("nodes")[node].value("children",Json::array()))visit(u32(child));};
        const auto &roots=j.at("scenes")[0].at("nodes");demand(roots.is_array()&&roots.size()<=256,"Invalid scene roots");
        for(const auto &root:roots){const auto node=u32(root);demand(node<out.nodes.size()&&out.nodes[node].parent<0,"Scene root has a parent");visit(node);}
    } else for(unsigned i=0;i<out.nodes.size();++i)active.insert(i);
    const auto &skin=j.at("skins")[0];for(auto &v:skin.at("joints"))out.joints.push_back(u32(v));
    demand(!out.joints.empty()&&out.joints.size()<=128,"Skin joint budget exceeded");
    for(auto joint:out.joints)demand(active.contains(joint),"Skin joint is outside the imported scene");
    out.root=skin.contains("skeleton")?u32(skin.at("skeleton")):out.joints[0];
    if(!skin.contains("skeleton")) {
        demand(out.root<out.nodes.size(),"Invalid skin joint");while(out.nodes[out.root].parent>=0)out.root=unsigned(out.nodes[out.root].parent);
    }
    if(skin.contains("inverseBindMatrices")) {
        const auto a=r.access(u32(skin.at("inverseBindMatrices")),"MAT4");demand(a.type==5126&&a.count==out.joints.size(),"Invalid inverse bind accessor");
        for(unsigned i=0;i<a.count;++i){Matrix m{};for(unsigned c=0;c<16;++c)m[c]=r.number(a,i,c);out.inverseBind.push_back(m);}
    } else out.inverseBind.resize(out.joints.size(),matrix({}));
    std::set<unsigned> usedMeshes;
    for(unsigned ni=0;ni<out.nodes.size();++ni) {
        const auto &n=j.at("nodes")[ni];if(!n.contains("mesh"))continue;
        demand(active.contains(ni),"Skinned mesh outside imported scene is unsupported");
        demand(n.contains("skin")&&u32(n.at("skin"))==0&&!n.contains("weights"),"Rigid nodes/morph weights are unsupported in skeletal assets");
        const auto mi=u32(n.at("mesh"));demand(usedMeshes.insert(mi).second,"Instanced skinned mesh nodes are unsupported");
        const auto &mesh=j.at("meshes").at(mi);demand(!mesh.contains("weights"),"Morph weights are unsupported");
        for(const auto &p:mesh.at("primitives")) {
            demand(out.primitives.size()<32&&p.value("mode",4)==4&&!p.contains("targets"),"Expected at most 32 triangle primitives without morphs");
            const auto &a=p.at("attributes");
            for(auto it=a.begin();it!=a.end();++it)demand(it.key()=="POSITION"||it.key()=="NORMAL"||it.key()=="TEXCOORD_0"||it.key()=="JOINTS_0"||it.key()=="WEIGHTS_0","Unsupported skeletal vertex attribute (four influences maximum)");
            auto pos=r.access(u32(a.at("POSITION")),"VEC3"),norm=r.access(u32(a.at("NORMAL")),"VEC3"),
                 joints=r.access(u32(a.at("JOINTS_0")),"VEC4"),weights=r.access(u32(a.at("WEIGHTS_0")),"VEC4");
            demand(pos.type==5126&&norm.type==5126&&pos.count<=8192&&norm.count==pos.count&&joints.count==pos.count&&weights.count==pos.count&&
                (joints.type==5121||joints.type==5123)&&!joints.normalized&&
                (weights.type==5126||weights.normalized),"Invalid skeletal vertex accessors");
            std::optional<Access> uv;if(a.contains("TEXCOORD_0")){uv=r.access(u32(a.at("TEXCOORD_0")),"VEC2");demand(uv->count==pos.count&&uv->type==5126,"Invalid skeletal UVs");}
            SkinnedPrimitive primitive;primitive.node=ni;
            if(p.contains("material"))primitive.material=material(j.at("materials").at(u32(p.at("material"))));
            for(unsigned i=0;i<pos.count;++i) {
                MeshVertex v{{r.number(pos,i,0),r.number(pos,i,1),r.number(pos,i,2)},
                             {r.number(norm,i,0),r.number(norm,i,1),r.number(norm,i,2)},{}};
                if(uv)v.uv={r.number(*uv,i,0),r.number(*uv,i,1)};
                float sum{};for(unsigned k=0;k<4;++k){v.joints[k]=r.integer(joints,i,k);v.weights[k]=r.number(weights,i,k);demand(v.weights[k]>=0,"Negative skin weight");sum+=v.weights[k];}
                demand(sum>1e-6F&&std::abs(sum-1)<=.02F,"Skin weights are not normalized");
                for(auto &w:v.weights)w/=sum;primitive.mesh.vertices.push_back(v);
            }
            if(p.contains("indices")) {
                auto ix=r.access(u32(p.at("indices")),"SCALAR");demand(ix.type!=5126&&!ix.normalized&&ix.count%3==0,"Invalid triangle index accessor");
                for(unsigned i=0;i<ix.count;++i){auto v=r.integer(ix,i);demand(v<pos.count,"Skin triangle index out of bounds");primitive.mesh.indices.push_back(std::uint16_t(v));}
            } else {demand(pos.count%3==0,"Non-indexed triangles have an incomplete face");for(unsigned i=0;i<pos.count;++i)primitive.mesh.indices.push_back(std::uint16_t(i));}
            out.primitives.push_back(std::move(primitive));
        }
    }
    demand(j.value("animations",Json::array()).size()<=64,"Animation clip budget exceeded");
    std::size_t totalKeys{};
    for(const auto &anim:j.value("animations",Json::array())) {
        Clip c;c.name=anim.value("name","clip"+std::to_string(out.clips.size()));
        demand(anim.at("channels").size()<=768&&anim.at("samplers").size()<=768,"Animation channel budget exceeded");
        std::size_t keys{};
        for(const auto &channel:anim.at("channels")) {
            const auto &target=channel.at("target");const auto path=target.at("path").get<std::string>();
            demand(path=="translation"||path=="rotation"||path=="scale","Morph animation is unsupported");
            const auto &sampler=anim.at("samplers").at(u32(channel.at("sampler")));
            const auto mode=sampler.value("interpolation",std::string("LINEAR"));demand(mode=="LINEAR"||mode=="STEP","CUBICSPLINE animation is unsupported");
            const auto times=r.access(u32(sampler.at("input")),"SCALAR"),values=r.access(u32(sampler.at("output")),path=="rotation"?"VEC4":"VEC3");
            demand(times.type==5126&&values.type==5126&&times.count==values.count&&times.count<=4096,"Invalid animation sampler");
            keys+=times.count;totalKeys+=times.count;demand(keys<=131072&&totalKeys<=131072,"Animation key budget exceeded");
            Channel ch;ch.node=u32(target.at("node"));ch.path=path=="rotation"?ChannelPath::rotation:path=="scale"?ChannelPath::scale:ChannelPath::translation;ch.step=mode=="STEP";
            for(unsigned i=0;i<times.count;++i) {const float t=r.number(times,i);ch.times.push_back(t);c.duration=std::max(c.duration,double(t));
                std::array<float,4> v{};for(unsigned k=0;k<values.components;++k)v[k]=r.number(values,i,k);ch.values.push_back(v);}
            c.channels.push_back(std::move(ch));
        }
        out.clips.push_back(std::move(c));
    }
    out.diagnostics={"glTF right-handed Y-up meters; four influences; one skin; positive TRS; LINEAR/STEP; no morphs/extensions/embedded textures"};
    validate(out);return out;
}
} // namespace mrr::character
