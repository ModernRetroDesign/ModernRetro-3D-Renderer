// SPDX-License-Identifier: MIT
// Project-owned bounded AVI 1.0 muxer. Lossless uncompressed SDR BGR24 + stereo PCM16.
// Format authority: https://learn.microsoft.com/windows/win32/directshow/avi-riff-file-reference
#include "Avi.hpp"
#include "../project/ProjectIo.hpp"
#include <cstdio>
#include <limits>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
namespace mrr::recording {
namespace {
void demand(bool b,const char *why){if(!b)throw std::runtime_error(why);}
class File {
  public:
    explicit File(const std::filesystem::path &path) {
#ifdef _WIN32
        handle_=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        demand(handle_!=INVALID_HANDLE_VALUE,"Cannot exclusively create private recording stage");
#else
        handle_=::open(path.c_str(),O_CREAT|O_EXCL|O_RDWR|O_NOFOLLOW,0600);
        demand(handle_>=0,"Cannot exclusively create private recording stage");
#endif
    }
    ~File(){close();}
    void close() noexcept {
#ifdef _WIN32
        if(handle_!=INVALID_HANDLE_VALUE){CloseHandle(handle_);handle_=INVALID_HANDLE_VALUE;}
#else
        if(handle_>=0){::close(handle_);handle_=-1;}
#endif
    }
    void flush() {
#ifdef _WIN32
        demand(FlushFileBuffers(handle_)!=0,"Recording flush failed");
#else
        demand(::fsync(handle_)==0,"Recording flush failed");
#endif
    }
    void seek(std::uint64_t position) {
#ifdef _WIN32
        LARGE_INTEGER p{};p.QuadPart=LONGLONG(position);demand(SetFilePointerEx(handle_,p,nullptr,FILE_BEGIN)!=0,"Recording seek failed");
#else
        demand(::lseek(handle_,off_t(position),SEEK_SET)>=0,"Recording seek failed");
#endif
        position_=position;
    }
    void write(std::span<const char> bytes) {
        while(!bytes.empty()) {
#ifdef _WIN32
            DWORD n{};demand(WriteFile(handle_,bytes.data(),DWORD(bytes.size()),&n,nullptr)!=0&&n>0,"Recording write failed");
#else
            const auto n=::write(handle_,bytes.data(),bytes.size());demand(n>0,"Recording write failed");
#endif
            bytes=bytes.subspan(std::size_t(n));position_+=std::uint64_t(n);
        }
    }
    void u32(std::uint32_t v){char b[4];for(unsigned n=0;n<4;++n)b[n]=char(v>>(n*8));write(b);}
    void u16(std::uint16_t v){const char b[2]{char(v),char(v>>8)};write(b);}
    void four(std::string_view v){demand(v.size()==4,"Invalid RIFF identifier");write({v.data(),4});}
    std::uint64_t position()const{return position_;}
  private:
    std::uint64_t position_{};
#ifdef _WIN32
    HANDLE handle_=INVALID_HANDLE_VALUE;
#else
    int handle_=-1;
#endif
};
}
struct Avi::Impl {
    Options options;std::filesystem::path stage;std::unique_ptr<File> file;
    std::uint64_t movieList{},movieBase{},mainFrames{},videoFrames{},audioLength{};
    std::uint32_t frames{},samples{};
    struct Index {std::string kind;std::uint32_t offset{},size{},flags{};};
    std::vector<Index> index;
    std::uint64_t chunk(std::string_view kind){file->four(kind);const auto pos=file->position();file->u32(0);return pos;}
    void patch(std::uint64_t at,std::uint32_t value){auto end=file->position();file->seek(at);file->u32(value);file->seek(end);}
    void end(std::uint64_t at){const auto size=file->position()-at-4;demand(size<=UINT32_MAX,"AVI chunk overflow");patch(at,std::uint32_t(size));if(size%2)file->write(std::span<const char>("\0",1));}
    void stream(bool audio) {
        auto list=chunk("LIST");file->four("strl");auto header=chunk("strh");
        file->four(audio?"auds":"vids");if(audio)file->u32(0);else file->four("DIB ");
        file->u32(0);file->u16(0);file->u16(0);file->u32(0);
        file->u32(audio?4:1);file->u32(audio?192000:options.rate);file->u32(0);
        if(audio)audioLength=file->position();else videoFrames=file->position();file->u32(0);
        file->u32(audio?192000/options.rate:options.width*options.height*3+options.height*3);
        file->u32(UINT32_MAX);file->u32(audio?4:0);
        file->u16(0);file->u16(0);file->u16(audio?0:std::uint16_t(options.width));file->u16(audio?0:std::uint16_t(options.height));end(header);
        const auto format=chunk("strf");
        if(audio){file->u16(1);file->u16(2);file->u32(48000);file->u32(192000);file->u16(4);file->u16(16);}
        else {file->u32(40);file->u32(options.width);file->u32(options.height);file->u16(1);file->u16(24);file->u32(0);
            file->u32(((options.width*3+3)&~3U)*options.height);for(unsigned n=0;n<4;++n)file->u32(0);}
        end(format);end(list);
    }
    void payload(std::string kind,std::span<const char> data,bool key) {
        demand(file->position()-movieBase<=UINT32_MAX&&data.size()<=UINT32_MAX,"AVI index overflow");
        index.push_back({kind,std::uint32_t(file->position()-movieBase),std::uint32_t(data.size()),key?0x10U:0U});
        const auto start=chunk(kind);file->write(data);end(start);
    }
};
Avi::Avi(const Options &options):impl_(std::make_unique<Impl>()) {
    validate(options);auto &s=*impl_;s.options=options;
    const auto root=std::filesystem::absolute(options.file).parent_path();project::safeRoot(root);
    const auto destination=project::confined(root,options.file.filename().generic_string());
    demand(!std::filesystem::exists(destination),"Recording output already exists; choose a new name");
    s.stage=project::confined(root,".recording-"+project::token()+".partial");s.file=std::make_unique<File>(s.stage);
    auto &f=*s.file;f.four("RIFF");f.u32(0);f.four("AVI ");
    const auto headers=s.chunk("LIST");f.four("hdrl");const auto main=s.chunk("avih");
    f.u32(1000000/options.rate);f.u32(options.width*options.height*3*options.rate+(options.audio?192000:0));
    f.u32(0);f.u32(0x10|(options.audio?0x100:0));s.mainFrames=f.position();f.u32(0);f.u32(0);
    f.u32(options.audio?2:1);f.u32(options.width*options.height*3+options.height*3);f.u32(options.width);f.u32(options.height);
    for(unsigned n=0;n<4;++n)f.u32(0);s.end(main);s.stream(false);if(options.audio)s.stream(true);s.end(headers);
    const auto info=s.chunk("LIST");f.four("INFO");const auto comment=s.chunk("ICMT");
    f.write({privateMarker.data(),privateMarker.size()});f.write(std::span<const char>("\0",1));s.end(comment);s.end(info);
    s.movieList=s.chunk("LIST");s.movieBase=f.position();f.four("movi");
}
Avi::~Avi()=default;
bool Avi::fits(std::size_t videoBytes,std::size_t audioBytes) const {
    const auto &s=*impl_;
    return s.file->position()+videoBytes+audioBytes+32+(s.index.size()+2)*16+8<=s.options.maximumBytes;
}
void Avi::frame(const RgbaImage &image,std::span<const std::int16_t> pcm) {
    auto &s=*impl_;demand(image.width==s.options.width&&image.height==s.options.height&&image.rgba.size()==std::size_t(image.width)*image.height*4,"Recording image dimensions changed");
    const auto pitch=(image.width*3+3)&~3U;std::vector<char> rgb(std::size_t(pitch)*image.height,0);
    for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x) {
        const auto source=(std::size_t(y)*image.width+x)*4,target=std::size_t(image.height-1-y)*pitch+x*3;
        rgb[target]=char(image.rgba[source+2]);rgb[target+1]=char(image.rgba[source+1]);rgb[target+2]=char(image.rgba[source]);
    }
    demand(fits(rgb.size(),pcm.size_bytes()),"Recording byte limit reached");s.payload("00db",rgb,true);
    if(s.options.audio) {
        demand(pcm.size()==std::size_t(48000/s.options.rate)*2,"Recording audio frame count mismatch");
        std::vector<char> little(pcm.size()*2);for(std::size_t n=0;n<pcm.size();++n){little[n*2]=char(pcm[n]);little[n*2+1]=char(std::uint16_t(pcm[n])>>8);}
        s.payload("01wb",little,false);s.samples+=std::uint32_t(pcm.size()/2);
    }
    ++s.frames;
}
std::uint64_t Avi::finish() {
    auto &s=*impl_;demand(s.frames>0,"No video frames captured; incomplete stage retained");s.end(s.movieList);
    const auto index=s.chunk("idx1");for(const auto &entry:s.index){s.file->four(entry.kind);s.file->u32(entry.flags);s.file->u32(entry.offset);s.file->u32(entry.size);}s.end(index);
    s.patch(s.mainFrames,s.frames);s.patch(s.videoFrames,s.frames);if(s.options.audio)s.patch(s.audioLength,s.samples);
    const auto bytes=s.file->position();demand(bytes-8<=UINT32_MAX,"Recording exceeds AVI 1.0 bound");s.patch(4,std::uint32_t(bytes-8));s.file->flush();s.file->close();
    const auto root=std::filesystem::absolute(s.options.file).parent_path();
    project::publishNewFile(s.stage,project::confined(root,s.options.file.filename().generic_string()));return bytes;
}
} // namespace mrr::recording
