// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Character.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
namespace mrr::character {
namespace {
void demand(bool b, const char *s) { if (!b) throw std::runtime_error(s); }
bool finite(Vec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
Quaternion unit(Quaternion q) {
    const float n=std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w);
    demand(std::isfinite(n)&&n>1e-6F,"Invalid joint quaternion");
    return {q.x/n,q.y/n,q.z/n,q.w/n};
}
Quaternion conjugate(Quaternion q) { return {-q.x,-q.y,-q.z,q.w}; }
Quaternion product(Quaternion a, Quaternion b) {
    return unit({a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
                 a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
                 a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,
                 a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z});
}
Vec3 lerp(Vec3 a,Vec3 b,float t) { return a+(b-a)*t; }
const Clip &clip(const SkeletalModel &m, const std::string &name) {
    auto it=std::ranges::find(m.clips,name,&Clip::name);
    demand(it!=m.clips.end(),"Unknown animation clip"); return *it;
}
}
Quaternion slerp(Quaternion a, Quaternion b,float t) {
    a=unit(a); b=unit(b); t=std::clamp(t,0.F,1.F);
    float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
    if(d<0) { b={-b.x,-b.y,-b.z,-b.w}; d=-d; }
    float x=1-t,y=t;
    if(d<.9995F) { const float angle=std::acos(std::clamp(d,-1.F,1.F));
        x=std::sin((1-t)*angle)/std::sin(angle); y=std::sin(t*angle)/std::sin(angle); }
    return unit({x*a.x+y*b.x,x*a.y+y*b.y,x*a.z+y*b.z,x*a.w+y*b.w});
}
Matrix matrix(const LocalPose &p) {
    demand(finite(p.translation)&&finite(p.scale)&&p.scale.x>1e-5F&&p.scale.y>1e-5F&&p.scale.z>1e-5F,
           "Invalid joint translation/scale (positive scale required)");
    for(float v:{p.translation.x,p.translation.y,p.translation.z})demand(std::abs(v)<=100000,"Joint translation budget exceeded");
    for(float v:{p.scale.x,p.scale.y,p.scale.z})demand(v<=10000,"Joint scale budget exceeded");
    const auto q=unit(p.rotation); const auto x=q.x,y=q.y,z=q.z,w=q.w;
    return {(1-2*y*y-2*z*z)*p.scale.x,(2*x*y+2*w*z)*p.scale.x,(2*x*z-2*w*y)*p.scale.x,0,
            (2*x*y-2*w*z)*p.scale.y,(1-2*x*x-2*z*z)*p.scale.y,(2*y*z+2*w*x)*p.scale.y,0,
            (2*x*z+2*w*y)*p.scale.z,(2*y*z-2*w*x)*p.scale.z,(1-2*x*x-2*y*y)*p.scale.z,0,
            p.translation.x,p.translation.y,p.translation.z,1};
}
Matrix inverse(const Matrix &m) {
    double a[4][8]{};
    for(unsigned r=0;r<4;++r) for(unsigned c=0;c<4;++c) { a[r][c]=m[c*4+r]; a[r][c+4]=r==c; }
    for(unsigned c=0;c<4;++c) {
        unsigned pivot=c; for(unsigned r=c+1;r<4;++r) if(std::abs(a[r][c])>std::abs(a[pivot][c])) pivot=r;
        demand(std::isfinite(a[pivot][c])&&std::abs(a[pivot][c])>1e-10,"Singular skin transform");
        for(unsigned j=0;j<8;++j) std::swap(a[c][j],a[pivot][j]);
        const double d=a[c][c]; for(double &v:a[c]) v/=d;
        for(unsigned r=0;r<4;++r) if(r!=c) { const double f=a[r][c]; for(unsigned j=0;j<8;++j) a[r][j]-=f*a[c][j]; }
    }
    Matrix out{}; for(unsigned r=0;r<4;++r) for(unsigned c=0;c<4;++c) {
        out[c*4+r]=float(a[r][c+4]); demand(std::isfinite(out[c*4+r]),"Invalid inverse transform"); }
    return out;
}
Vec3 transformPoint(const Matrix &m,Vec3 v) {
    return {m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12],m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13],
            m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]};
}
Pose restPose(const SkeletalModel &m) { Pose p; for(auto &n:m.nodes) p.push_back(n.rest); return p; }
Pose sample(const SkeletalModel &m,const Clip &c,double seconds,bool loop) {
    demand(std::isfinite(seconds)&&c.duration>=0,"Invalid animation time");
    const double t=c.duration>0 ? (loop ? std::fmod(std::max(0.,seconds),c.duration) : std::clamp(seconds,0.,c.duration)) : 0;
    Pose p=restPose(m);
    for(auto &ch:c.channels) {
        demand(ch.node<p.size()&&!ch.times.empty()&&ch.times.size()==ch.values.size(),"Invalid animation channel");
        auto it=std::upper_bound(ch.times.begin(),ch.times.end(),float(t));
        const auto b=it==ch.times.end()?ch.times.size()-1:std::size_t(it-ch.times.begin());
        const auto a=b?b-1:0;
        const float f=ch.step||a==b?0:std::clamp(float((t-ch.times[a])/(ch.times[b]-ch.times[a])),0.F,1.F);
        const auto &x=ch.values[a],&y=ch.values[b];
        if(ch.path==ChannelPath::rotation) p[ch.node].rotation=slerp({x[0],x[1],x[2],x[3]},{y[0],y[1],y[2],y[3]},f);
        else { auto v=lerp({x[0],x[1],x[2]},{y[0],y[1],y[2]},f);
            if(ch.path==ChannelPath::translation) p[ch.node].translation=v; else p[ch.node].scale=v; }
    }
    return p;
}
Pose blend(const Pose &a,const Pose &b,float f) {
    demand(a.size()==b.size()&&std::isfinite(f),"Incompatible animation blend"); Pose out=a;
    for(unsigned i=0;i<a.size();++i) out[i]={lerp(a[i].translation,b[i].translation,f),
        slerp(a[i].rotation,b[i].rotation,f),lerp(a[i].scale,b[i].scale,f)};
    return out;
}
Vec3 constrainRoot(const SkeletalModel &m,Pose &p,RootPolicy policy) {
    demand(p.size()==m.nodes.size()&&m.root<p.size()&&std::isfinite(policy.maximumTranslation)&&policy.maximumTranslation>=0,
           "Invalid root policy");
    auto &root=p[m.root]; const auto &rest=m.nodes[m.root].rest;
    Vec3 delta=root.translation-rest.translation; const float length=std::sqrt(dot(delta,delta));
    const Vec3 retained=length>policy.maximumTranslation&&length>0?delta*(policy.maximumTranslation/length):delta;
    root.translation=rest.translation+retained;
    if(!policy.rotation) root.rotation=rest.rotation;
    return delta-retained;
}
std::vector<Matrix> globals(const SkeletalModel &m,const Pose &p) {
    demand(p.size()==m.nodes.size(),"Pose differs from skeleton");
    std::vector<Matrix> out(p.size()); std::vector<unsigned> state(p.size());
    std::function<void(unsigned)> visit=[&](unsigned i) {
        demand(i<p.size()&&state[i]!=1,"Cyclic/invalid skeleton hierarchy"); if(state[i]==2) return;
        state[i]=1; out[i]=matrix(p[i]); const int parent=m.nodes[i].parent;
        if(parent>=0) { visit(unsigned(parent)); out[i]=multiply(out[unsigned(parent)],out[i]); }
        for(float v:out[i])demand(std::isfinite(v)&&std::abs(v)<=1e8F,"Joint hierarchy transform overflow");
        state[i]=2;
    };
    for(unsigned i=0;i<p.size();++i) visit(i); return out;
}
std::vector<Matrix> skinPalette(const SkeletalModel &m,const Pose &p) {
    return skinPaletteFromGlobals(m,globals(m,p));
}
std::vector<Matrix> skinPaletteFromGlobals(const SkeletalModel &m,std::span<const Matrix> g) {
    demand(g.size()==m.nodes.size(),"Global pose differs from skeleton");std::vector<Matrix> out;out.reserve(m.joints.size());
    demand(m.joints.size()==m.inverseBind.size(),"Inverse bind count differs");
    for(unsigned i=0;i<m.joints.size();++i) { demand(m.joints[i]<g.size(),"Unknown skin joint");
        out.push_back(multiply(g[m.joints[i]],m.inverseBind[i])); }
    return out;
}
MeshData skinCpu(const MeshData &mesh,const std::vector<Matrix> &palette) {
    MeshData out=mesh;
    for(auto &v:out.vertices) {
        Matrix m{}; float total{};
        for(unsigned j=0;j<4;++j) { const float w=v.weights[j]; demand(std::isfinite(w)&&w>=0,"Invalid skin weight");
            if(!w) continue; demand(v.joints[j]<palette.size(),"Skin joint outside palette");
            for(unsigned k=0;k<16;++k) m[k]+=palette[v.joints[j]][k]*w; total+=w; }
        if(!total) continue;
        demand(std::abs(total-1)<.002F,"Unnormalized skin weights");
        v.position=transformPoint(m,v.position);
        // Inverse transpose of the same blended matrix used by the GPU.
        const auto n=v.normal;
        const float determinant=m[0]*(m[5]*m[10]-m[9]*m[6])-m[4]*(m[1]*m[10]-m[9]*m[2])+m[8]*(m[1]*m[6]-m[5]*m[2]);
        if(std::abs(determinant)>1e-8F) {
            const auto inv=inverse(m);
            v.normal=normalized({inv[0]*n.x+inv[1]*n.y+inv[2]*n.z,
                                 inv[4]*n.x+inv[5]*n.y+inv[6]*n.z,
                                 inv[8]*n.x+inv[9]*n.y+inv[10]*n.z},{0,1,0});
        } else v.normal=normalized(n,{0,1,0});
        v.weights={}; v.joints={};
    }
    return out;
}
void validate(const SkeletalModel &m) {
    demand(!m.nodes.empty()&&m.nodes.size()<=256&&!m.joints.empty()&&m.joints.size()<=128&&
        m.root<m.nodes.size()&&m.inverseBind.size()==m.joints.size(),"Skeleton budget/skin invalid");
    std::set<std::string> names; std::set<unsigned> joints;
    for(auto &n:m.nodes) { demand(!n.name.empty()&&n.name.size()<=128&&names.insert(n.name).second,"Joint names must be unique");
        static_cast<void>(matrix(n.rest)); }
    auto g=globals(m,restPose(m));
    for(unsigned i=0;i<m.joints.size();++i) { unsigned j=m.joints[i];
        demand(j<m.nodes.size()&&joints.insert(j).second,"Duplicate/invalid skin joint");
        int p=int(j); while(p>=0&&unsigned(p)!=m.root) p=m.nodes[unsigned(p)].parent;
        demand(p>=0,"Skin root is not a joint ancestor");
        for(float v:m.inverseBind[i]) demand(std::isfinite(v)&&std::abs(v)<1e8F,"Invalid inverse bind matrix");
        const auto &bind=m.inverseBind[i];
        demand(std::abs(bind[3])+std::abs(bind[7])+std::abs(bind[11])+std::abs(bind[15]-1)<1e-5F,"Inverse bind matrices must be affine");
        static_cast<void>(inverse(m.inverseBind[i])); }
    demand(!m.primitives.empty()&&m.primitives.size()<=32&&m.clips.size()<=64,"Character primitive/clip budget");
    std::size_t vertices{};
    for(auto &p:m.primitives) { vertices+=p.mesh.vertices.size(); demand(p.node<m.nodes.size()&&
        !p.mesh.vertices.empty()&&p.mesh.indices.size()%3==0&&p.mesh.indices.size()<=24576,"Invalid character mesh");
        validateMaterial(p.material);
        for(auto i:p.mesh.indices) demand(i<p.mesh.vertices.size(),"Mesh index outside vertices");
        for(auto &v:p.mesh.vertices) { demand(finite(v.position)&&finite(v.normal)&&dot(v.normal,v.normal)>1e-8F,"Invalid character vertex");
            float sum{}; for(unsigned i=0;i<4;++i) { demand(std::isfinite(v.weights[i])&&v.weights[i]>=0&&v.joints[i]<m.joints.size(),"Invalid vertex influence");sum+=v.weights[i]; }
            demand(std::abs(sum-1)<.002F,"Skin weights must sum to one"); }
    }
    demand(vertices<=8192,"Character vertex budget exceeded");
    std::set<std::string> clips;
    for(auto &c:m.clips) {
        demand(!c.name.empty()&&c.name.size()<=128&&clips.insert(c.name).second&&std::isfinite(c.duration)&&c.duration>=0&&c.duration<=3600&&c.channels.size()<=768,"Invalid animation clip");
        std::set<std::pair<unsigned,ChannelPath>> channels;
        for(auto &ch:c.channels) { demand(ch.node<m.nodes.size()&&channels.emplace(ch.node,ch.path).second&&
            !ch.times.empty()&&ch.times.size()<=4096&&ch.times.size()==ch.values.size(),"Invalid animation channel");
            float last=-1; for(unsigned i=0;i<ch.times.size();++i) {
                const auto t=ch.times[i]; demand(std::isfinite(t)&&t>=0&&t>last&&t<=c.duration,"Animation times must increase");last=t;
                auto v=ch.values[i]; for(float x:v) demand(std::isfinite(x)&&std::abs(x)<100000,"Invalid animation key");
                if(ch.path==ChannelPath::rotation) static_cast<void>(unit({v[0],v[1],v[2],v[3]}));
                if(ch.path==ChannelPath::scale) demand(v[0]>1e-5F&&v[1]>1e-5F&&v[2]>1e-5F&&v[0]<=10000&&v[1]<=10000&&v[2]<=10000,"Animation scales must be positive and bounded");
            }
        }
    }
}
void Controller::reset() { *this=Controller{}; }
Pose Controller::update(const SkeletalModel &m,const PlaybackRequest &r,std::uint64_t frame,double clock,RootPolicy policy) {
    demand(std::isfinite(clock)&&std::isfinite(r.rate)&&r.rate>=0&&r.rate<=16&&std::isfinite(r.offset)&&
           std::isfinite(r.fade)&&r.fade>=0&&r.fade<=10,"Invalid animation playback settings");
    if(frame_&&(frame<*frame_||clock<lastClock_)) reset();
    if(frame_&&frame==*frame_) {diagnostics_.completionEvent=false;return pose_;}
    const double dt=frame_?clock-lastClock_:0;
    const bool changed=!frame_||r.clip!=request_.clip||r.revision!=request_.revision;
    diagnostics_.completionEvent=false;
    if(changed&&(!frame_||r.priority>=request_.priority||diagnostics_.completed||request_.loop)) {
        from_=pose_; diagnostics_.previous=diagnostics_.current; request_=r; elapsed_=r.offset; fadeElapsed_=0;
        diagnostics_.current=r.clip; diagnostics_.reason=r.observedSeconds?"observed source phase":"state transition; local snapshot clock";
        diagnostics_.completed=false;
    } else { const double rate=changed?request_.rate:r.rate;elapsed_+=dt*rate;fadeElapsed_+=dt;request_.rate=rate;
        if(changed){diagnostics_.reason="priority hold; source requested "+r.clip;request_.observedSeconds.reset();}
        if(!changed) { request_.loop=r.loop; request_.observedSeconds=r.observedSeconds; } }
    const auto &c=clip(m,request_.clip);
    if(request_.observedSeconds) { demand(std::isfinite(*request_.observedSeconds)&&*request_.observedSeconds>=0,"Invalid observed animation phase"); elapsed_=*request_.observedSeconds; }
    const bool completed=!request_.loop&&elapsed_>=c.duration;
    diagnostics_.completionEvent=completed&&!diagnostics_.completed; diagnostics_.completed=completed;
    diagnostics_.looping=request_.loop;
    diagnostics_.rate=request_.rate;
    diagnostics_.observedPhase=request_.observedSeconds.has_value();
    diagnostics_.seconds=elapsed_;
    diagnostics_.phase=c.duration>0?(request_.loop?std::fmod(std::max(0.,elapsed_),c.duration)/c.duration:std::clamp(elapsed_/c.duration,0.,1.)):0;
    pose_=sample(m,c,elapsed_,request_.loop);
    diagnostics_.blendWeight=from_.size()==pose_.size()&&request_.fade>0?std::clamp(fadeElapsed_/request_.fade,0.,1.):1;
    if(diagnostics_.blendWeight<1) pose_=blend(from_,pose_,float(diagnostics_.blendWeight));
    diagnostics_.removedRoot=constrainRoot(m,pose_,policy);
    frame_=frame; lastClock_=clock; return pose_;
}
std::optional<unsigned> nodeIndex(const SkeletalModel &m,std::string_view name) {
    for(unsigned i=0;i<m.nodes.size();++i) if(m.nodes[i].name==name) return i; return {};
}
namespace {
std::optional<unsigned> mappedNode(const SkeletalModel &m,std::string name,const RetargetProfile &p) {
    if(auto it=p.aliases.find(name);it!=p.aliases.end()) name=it->second;
    return nodeIndex(m,name);
}
}
std::vector<std::string> validateRetarget(const SkeletalModel &s,const SkeletalModel &t,const RetargetProfile &p) {
    std::vector<std::string> errors; std::map<unsigned,unsigned> maps; std::set<unsigned> targets;
    if(p.joints.empty()||p.joints.size()>128) errors.push_back("Joint map budget/empty map");
    for(auto &j:p.joints) {
        auto a=mappedNode(s,j.source,p),b=mappedNode(t,j.target,p);
        if(!a||!b) { if(j.required) errors.push_back("Missing required joint: "+j.source+" -> "+j.target); continue; }
        if(!maps.emplace(*a,*b).second||!targets.insert(*b).second) errors.push_back("Conflicting joint mapping");
        if(!std::isfinite(j.translationScale)||j.translationScale<.01F||j.translationScale>100) errors.push_back("Unreasonable translation scale");
        try { static_cast<void>(unit(j.orientation)); } catch(...) { errors.push_back("Invalid orientation correction"); }
    }
    for(auto [a,b]:maps) {
        const int sp=s.nodes[a].parent,tp=t.nodes[b].parent;
        if(sp>=0&&maps.contains(unsigned(sp))&&int(maps[unsigned(sp)])!=tp) errors.push_back("Incompatible mapped parent hierarchy");
    }
    return errors;
}
Pose retarget(const SkeletalModel &s,const Pose &pose,const SkeletalModel &t,const RetargetProfile &profile) {
    demand(pose.size()==s.nodes.size()&&validateRetarget(s,t,profile).empty(),"Invalid retarget mapping/pose"); Pose out=restPose(t);
    for(auto &j:profile.joints) {
        auto a=mappedNode(s,j.source,profile),b=mappedNode(t,j.target,profile); if(!a||!b) continue;
        const auto &sr=s.nodes[*a].rest,&tr=t.nodes[*b].rest;
        auto delta=product(conjugate(unit(sr.rotation)),pose[*a].rotation);
        const auto correction=unit(j.orientation);
        delta=product(product(correction,delta),conjugate(correction));
        out[*b].rotation=product(tr.rotation,delta);
        float scale=j.translationScale;
        if(profile.scaleByBoneLength) {
            float sl=std::sqrt(dot(sr.translation,sr.translation)),tl=std::sqrt(dot(tr.translation,tr.translation));
            if(sl>1e-5F&&tl>1e-5F) scale*=std::clamp(tl/sl,.01F,100.F);
        }
        auto d=pose[*a].translation-sr.translation;
        d=transformPoint(matrix({{},correction,{1,1,1}}),d);
        out[*b].translation=tr.translation+d*scale;
        out[*b].scale={tr.scale.x*pose[*a].scale.x/sr.scale.x,tr.scale.y*pose[*a].scale.y/sr.scale.y,tr.scale.z*pose[*a].scale.z/sr.scale.z};
    }
    static_cast<void>(globals(t,out)); return out;
}
std::optional<Matrix> attachmentTransform(const SkeletalModel &m,const Pose &p,const Attachment &a,std::string_view state) {
    if(!a.states.empty()&&!a.states.contains(std::string(state)))return {};
    if(!nodeIndex(m,a.joint))return {};
    return attachmentFromGlobals(m,globals(m,p),a,state);
}
std::optional<Matrix> attachmentFromGlobals(const SkeletalModel &m,std::span<const Matrix> g,const Attachment &a,std::string_view state) {
    demand(g.size()==m.nodes.size(),"Attachment globals differ from skeleton");
    if(!a.states.empty()&&!a.states.contains(std::string(state))) return {};
    auto i=nodeIndex(m,a.joint); if(!i) return {};
    return multiply(g[*i],matrix(a.offset));
}
bool EventLedger::consume(std::uint64_t frame,std::uint64_t event) {
    if(frame<frame_) reset(); frame_=frame;
    std::erase_if(seen_,[&](const auto &e){return frame>e.second&&frame-e.second>4096;});
    return event&&seen_.emplace(event,frame).second;
}
void EventLedger::reset() { frame_=0;seen_.clear(); }
} // namespace mrr::character
