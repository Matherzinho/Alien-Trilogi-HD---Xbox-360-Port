#pragma once
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <vector>
void plat_log(const char*);

// HD02: índice em big-endian seguido de blocos ARGB prontos para upload.
// Os dois núcleos da geometria passam pelo mesmo textureLock antes da leitura.
class ExplorerHdTextures {
    struct Entry {std::uint64_t key; std::uint16_t x,y,w,h; unsigned offset,sprite;};
    static_assert(sizeof(Entry)==24);
    std::map<const std::vector<unsigned>*,std::uint64_t> pages;
    std::map<std::uint64_t,std::vector<Entry>> entries;
    std::FILE* file=nullptr;
    bool enabled=false;
    bool openPack(const std::filesystem::path& root){
        auto* f=std::fopen((root/"hd360.bin").string().c_str(),"rb");
        if(!f)return false;
        unsigned header[2]{};
        bool valid=std::fread(header,8,1,f)==1&&header[0]==0x48443032&&header[1]&&header[1]<=4096;
        unsigned offset=8+header[1]*24;
        for(unsigned i=0;valid&&i<header[1];++i){
            Entry e{};
            valid=std::fread(&e,sizeof e,1,f)==1&&e.offset==offset&&e.w&&e.h&&
                  e.x+e.w<=256&&e.y+e.h<=256&&e.sprite<=1&&offset<(512u<<20);
            if(valid){entries[e.key].push_back(e);offset+=e.w*e.h*16;}
        }
        if(!valid||std::fseek(f,0,SEEK_END)||std::ftell(f)!=long(offset)){
            entries.clear();std::fclose(f);plat_log("HD02: invalid pack");return false;
        }
        file=f;plat_log("HD02: ElectronicRave 2x");return true;
    }
public:
    static ExplorerHdTextures& current(){static auto* pack=new ExplorerHdTextures;return *pack;}
    bool enable(bool want,const std::filesystem::path& root){
        const bool was=enabled;
        enabled=want&&(file||openPack(root));
        return was!=enabled;
    }
    bool on()const{return enabled;}
    static std::uint64_t key(const unsigned char* a,size_t n,const unsigned char* b,size_t m){
        std::uint64_t h=0xcbf29ce484222325ull;
        for(size_t i=0;i<n;++i)h=(h^a[i])*0x100000001b3ull;
        for(size_t i=0;i<m;++i)h=(h^b[i])*0x100000001b3ull;
        return h;
    }
    void bind(const std::vector<unsigned>* p,std::uint64_t id){pages[p]=id;}
    void unbind(const std::vector<unsigned>* p){pages.erase(p);}
    bool isPage(const std::vector<unsigned>* p)const{return pages.contains(p);}
    unsigned offset(const std::vector<unsigned>* p)const{
        auto page=pages.find(p);
        if(page==pages.end())return 0;
        auto it=entries.find(page->second);
        return it==entries.end()?0:it->second.front().offset;
    }
    unsigned fullSpriteOffset(const std::vector<unsigned>& src,unsigned width,unsigned height)const{
        if(!enabled||!width||!height||width>256||height>256||src.size()!=size_t(width)*height)return 0;
        std::uint64_t id=0xcbf29ce484222325ull;
        for(unsigned pixel:src)
            for(int n=0;n<32;n+=8)id=(id^((pixel>>n)&255))*0x100000001b3ull;
        const auto found=entries.find(id);
        if(found==entries.end())return 0;
        unsigned offset=0;
        for(const auto& entry:found->second){
            if(!entry.sprite||entry.x||entry.y||entry.w!=width||entry.h!=height)return 0;
            offset=entry.offset;
        }
        return offset;
    }
    bool read(const std::vector<unsigned>& src,unsigned w,unsigned h,std::vector<unsigned>& out,bool& sprite){
        if(!enabled||!w||!h||w>256||h>256||src.size()!=size_t(w)*h)return false;
        auto page=pages.find(&src);
        sprite=page==pages.end();
        std::uint64_t id=0xcbf29ce484222325ull;
        // O índice de sprites do PC usa bytes BGRA, inclusive em uma CPU big-endian.
        if(sprite){
            for(unsigned pixel:src)for(int n=0;n<32;n+=8)id=(id^((pixel>>n)&255))*0x100000001b3ull;
        }else id=page->second;
        auto found=entries.find(id);
        if(found==entries.end())return false;
        out.resize(4*w*h);
        const auto& first=found->second.front();
        if(first.w!=w||first.h!=h){
            for(unsigned y=0;y<2*h;++y)for(unsigned x=0;x<2*w;++x)
                out[y*2*w+x]=src[(y/2)*w+x/2];
        }
        for(const auto& e:found->second){
            if(e.sprite!=sprite||e.x+e.w>w||e.y+e.h>h||std::fseek(file,e.offset,SEEK_SET))return false;
            unsigned* start=out.data()+4*w*e.y+2*e.x;
            if(e.w==w){
                if(std::fread(start,16*w*e.h,1,file)!=1)return false;
            }else for(unsigned y=0;y<2*e.h;++y)
                if(std::fread(start+2*w*y,8*e.w,1,file)!=1)return false;
        }
        return true;
    }
};

