#include "ExplorerHdTextures.h"
#include "ExplorerSaveState.h"
#include "ExplorerAssets.h"
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
std::vector<unsigned char> explorerRead(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("Missing asset: "+path.string());auto n=f.tellg();if(n<0)throw std::runtime_error("Cannot size asset");std::vector<unsigned char> data(static_cast<size_t>(n));f.seekg(0);if(!f.read(reinterpret_cast<char*>(data.data()),n))throw std::runtime_error("Cannot read asset");return data;}
ExplorerChunks explorerChunks(const std::filesystem::path& path){auto data=explorerRead(path);if(data.size()<12||std::string(data.begin(),data.begin()+4)!="FORM")throw std::runtime_error("Missing FORM header: "+path.string());ExplorerChunks result;for(size_t p=12;p+8<=data.size();){unsigned n=(unsigned(data[p+4])<<24)|(unsigned(data[p+5])<<16)|(unsigned(data[p+6])<<8)|data[p+7];if(p+8ull+n>data.size())throw std::runtime_error("Truncated FORM chunk");result[std::string(data.begin()+p,data.begin()+p+4)]={data.begin()+p+8,data.begin()+p+8+n};p+=8+n+(n&1);}return result;}
ExplorerTextures::~ExplorerTextures(){for(auto& [key,page]:pages)ExplorerHdTextures::current().unbind(&page);}
void ExplorerTextures::load(const std::filesystem::path& path,int transparentIndex){
    for(auto& [key,page]:pages)ExplorerHdTextures::current().unbind(&page);pages.clear();rects.clear();auto chunks=explorerChunks(path);auto word=[](const auto& b,size_t p){if(p+2>b.size())throw std::runtime_error("Truncated texture descriptor");return unsigned(b[p])|(unsigned(b[p+1])<<8);};
    for(auto& [tag,data]:chunks)if(tag.starts_with("TP")){
        unsigned page=unsigned(std::stoi(tag.substr(2)));auto palette=chunks.find("CL"+tag.substr(2));if(palette==chunks.end()||palette->second.size()<36)throw std::runtime_error("Texture palette missing");if(data.size()!=65536&&data.size()!=32768)throw std::runtime_error("Unexpected texture page extent");
        unsigned colors=data.size()==32768?16:256, banks=word(palette->second,0);
        if(!banks||4ull+banks*colors*2ull>palette->second.size())throw std::runtime_error("Truncated texture palettes");
        for(unsigned bank=0;bank<banks;++bank){auto& out=pages[page*256+bank];out.resize(65536);ExplorerHdTextures::current().bind(&out,ExplorerHdTextures::key(data.data(),data.size(),palette->second.data()+4+bank*colors*2,colors*2));
            for(unsigned i=0;i<65536;++i){unsigned index=data.size()==65536?data[i]:(data[i/2]>>((i&1)*4))&15;auto offset=4+(bank*colors+index)*2;auto c=word(palette->second,offset);out[i]=(int(index)==transparentIndex?0u:((c==0||(c&0x7fff)==0x7c1f)?0u:0xff000000u))|(((c&31)*255/31)<<16)|((((c>>5)&31)*255/31)<<8)|(((c>>10)&31)*255/31);if(int(index)==transparentIndex)out[i]=0;}
        }
    }
    for(auto& [tag,data]:chunks)if(tag.starts_with("BX")){unsigned count=word(data,0),page=unsigned(std::stoi(tag.substr(2)));if(2ull+count*6>data.size())throw std::runtime_error("Invalid BX texture rectangles");for(unsigned i=0;i<count;++i){auto p=2+i*6;unsigned bank=chunks.at("TP"+tag.substr(2)).size()==32768?word(data,p+4):0,key=page*256+bank;if(!pages.contains(key))throw std::runtime_error("Texture rectangle palette missing");rects.push_back({key,data[p],data[p+1],unsigned(data[p+2])+1,unsigned(data[p+3])+1});}}

}
unsigned ExplorerTextures::pixel(unsigned page,int x,int y)const{auto it=pages.find(page);if(it==pages.end())return 0xffff00ff;return it->second[(std::clamp(y,0,255))*256+std::clamp(x,0,255)];}
namespace {constexpr unsigned DoorRuntime=0x330000;}   // ExplorerLogic's copy of the original's 32-byte door records (+24 flags, +26 lock, +27 counter)
void ExplorerDoors::load(trilogy::original::PlayerControlMemory m,int travel){
    entries.clear();opened=closed=0;auto records=m.d(0xa0c5c);unsigned width=m.w(0xa0c30),height=m.w(0xa0c32);
    for(unsigned i=0;i<m.w(0xa0c20);++i){auto p=records+i*8;unsigned x=m.b(p),z=m.b(p+1);if(x>=width||z>=height)throw std::runtime_error("Door outside map grid");
        auto cell=m.d(0xa0c40)+(z*width+x)*16;int floor=m.b(p+5)*32;bool alongZ=m.b(p+6)&2;
        ExplorerDoor d{p,cell,m.b(p+6),m.b(p+4),unsigned(m.b(p+3))*4,m.b(cell+10),int(x*512+256+(alongZ?0:256))-m.w(0xa0c34),int(z*512+256+(alongZ?256:0))-m.w(0xa0c36),floor,floor+travel};
        d.gx=x;d.gz=z;d.steps=unsigned(std::max(2,travel/32));
        // 0x80022e00: a door flagged 64 starts open, its ceiling the whole travel above the floor, in the open-and-waiting task.
        d.target=(m.b(p+2)&64)!=0;if(d.target){d.state=ExplorerDoor::Waiting;d.step=d.raised=d.steps;}
        d.amount=d.previous=std::min(1.f,float(d.raised*32)/float(travel));
        for(int offset=-1;offset<=2;++offset){int cx=int(x)+(alongZ?0:offset),cz=int(z)+(alongZ?offset:0);if(cx<0||cz<0||cx>=int(width)||cz>=int(height))continue;auto c=m.d(0xa0c40)+(cz*width+cx)*16;d.cells.push_back(c);m.b(c+11,floor/32);m.b(c+13,(d.target?d.ceiling:d.floor)/32);m.b(c+7,(m.b(c+7)&127)|(d.target?0:128));}
        entries.push_back(std::move(d));
    }
}
void ExplorerDoors::open(trilogy::original::PlayerControlMemory m,unsigned i){
    auto& d=entries.at(i);const auto p=DoorRuntime+i*32;if(d.state!=ExplorerDoor::Closed||m.b(p+27)<m.b(p+26))return;
    // 0x80022920: 0x200 of noise, the start sound, flag 8 (moving), and the opening task.
    m.w(0xa0adc,0x200);m.b(p+24,m.b(p+24)|8);d.state=ExplorerDoor::Opening;d.target=true;++opened;if(sound)sound(0x2a,d);
}
void ExplorerDoors::tick(trilogy::original::PlayerControlMemory m,int x,int z,const std::function<bool(const ExplorerDoor&)>& extra){
    const unsigned width=m.w(0xa0c30),height=m.w(0xa0c32);
    for(unsigned i=0;i<entries.size();++i){auto& d=entries[i];d.previous=d.amount;const auto p=DoorRuntime+i*32;const bool alongZ=d.rotation&2;
        // 0x800223a0: the doorway is blocked while anyone stands in its middle two cells or the cells either side of them.
        auto blocked=[&]{for(int offset=0;offset<=1;++offset)for(int side=-1;side<=1;++side){int cx=int(d.gx)+(alongZ?side:offset),cz=int(d.gz)+(alongZ?offset:side);if(cx<0||cz<0||cx>=int(width)||cz>=int(height))continue;if(m.b(m.d(0xa0c40)+(cz*width+cx)*16+12))return true;}return false;};
        if(d.scripted){   // Survival: open while wanted, then after remaining, closing once the player is past 1024 across its line
            if(d.target){if(d.state==ExplorerDoor::Closed||d.state==ExplorerDoor::Closing){d.state=ExplorerDoor::Opening;if(sound)sound(0x2a,d);}
                else if(d.state==ExplorerDoor::Waiting){if(d.remaining)--d.remaining;else if(std::abs(alongZ?x-d.x:z-d.z)>1024&&!(extra&&extra(d)))d.target=false;}}
            if(!d.target&&(d.state==ExplorerDoor::Waiting||d.state==ExplorerDoor::Holding)){d.state=ExplorerDoor::Closing;if(sound)sound(0x2a,d);}
            if(d.state==ExplorerDoor::Opening){if(d.raised+1<d.steps){++d.raised;d.step=d.raised;}else{d.raised=d.steps-1;d.step=d.steps;d.state=ExplorerDoor::Waiting;if(sound)sound(0x2b,d);}}
            else if(d.state==ExplorerDoor::Closing){if(d.step)--d.step;if(blocked()){d.state=ExplorerDoor::Opening;d.target=true;}else if(!d.step){d.state=ExplorerDoor::Closed;d.raised=0;++closed;if(sound)sound(0x2b,d);}else if(d.raised)--d.raised;}
        }else{
        const bool full=m.b(p+27)>=m.b(p+26);
        switch(d.state){
        case ExplorerDoor::Closed:if(full)open(m,i);break;
        case ExplorerDoor::Opening:   // 0x80022b18: one 32 step a tick; the last step of the travel only finishes the move
            if(++d.step<d.steps){++d.raised;break;}
            d.step=d.steps;m.b(p+24,(m.b(p+24)&0xf7)|1);if(sound)sound(0x2b,d);d.remaining=d.hold;
            if(!d.hold||(m.b(p+24)&64)){m.b(p+27,0);d.state=ExplorerDoor::Waiting;}else d.state=ExplorerDoor::Holding;break;
        case ExplorerDoor::Holding:   // 0x800227bc
            if(d.remaining)--d.remaining;if(!d.remaining){if(m.b(p+24)&1)d.state=ExplorerDoor::Waiting;else{d.state=ExplorerDoor::Closed;d.target=false;}}break;
        case ExplorerDoor::Waiting:{   // 0x80022838: closes once its counter is full, the player is past 1024 across its line, and the way is clear
            const int across=std::abs(alongZ?x-d.x:z-d.z);
            if(full&&across>1024&&!(extra&&extra(d))&&!blocked()){m.b(p+24,m.b(p+24)|16);d.state=ExplorerDoor::Closing;d.target=false;if(sound)sound(0x2a,d);}break;}
        case ExplorerDoor::Closing:   // 0x800229b0: someone in the way sends it back up; at the bottom its counter resets
            if(d.step)--d.step;
            if(blocked()){m.b(p+24,(m.b(p+24)&0xef)|8);d.state=ExplorerDoor::Opening;d.target=true;if(sound)sound(0x2a,d);break;}
            if(!d.step){m.b(p+24,m.b(p+24)&0xee);d.remaining=d.hold;++closed;if(sound)sound(0x2b,d);if(!d.hold||!(m.b(p+24)&64)){m.b(p+27,0);d.state=ExplorerDoor::Closed;}else d.state=ExplorerDoor::Holding;break;}
            if(d.raised)--d.raised;break;
        }
        }
        const int travel=d.ceiling-d.floor;d.amount=std::min(1.f,float(d.raised*32)/float(std::max(1,travel)));
        const bool pass=d.amount>.85f;
        // The PlayStation's door code (0x80022300-0x80023000) writes only the ceiling and flag bytes: a door square keeps its map type
        // (6) open or shut, and a shut door blocks by its lowered ceiling and flag 0x80. Rewriting it as a wall (20) made explosives
        // that hit a shut door blast like at a wall instead of bursting harmlessly (DuckStation, 1.2, 2026-12-07).
        for(auto cell:d.cells){m.b(cell+7,(m.b(cell+7)&127)|(pass?0:128));m.b(cell+11,d.floor/32);m.b(cell+13,std::min(d.ceiling,d.floor+int(d.raised)*32)/32);}
    }
}

std::vector<unsigned char> explorerDecodeFrame(const std::vector<unsigned char>& in,unsigned start,unsigned expected){
    // Some BND sections end with an uncompressed final frame (BURSTER F005).
    if(start<=in.size()&&in.size()-start==expected)return {in.begin()+start,in.end()};
    std::vector<unsigned char> out;out.reserve(expected);unsigned p=start,mask=0;
    auto byte=[&](){if(p>=in.size())throw std::runtime_error("Truncated enemy sprite");return unsigned(in[p++]);};
    for(;;){mask>>=1;if(!(mask&0xff00))mask=0xff00|byte();if(!(mask&1)){if(out.size()>=expected)throw std::runtime_error("Enemy frame size mismatch");out.push_back(static_cast<unsigned char>(byte()));continue;}
        auto code=byte();int offset;unsigned count;
        if(code>=96){offset=int(code)-256;count=2;}else{auto distance=((code&15)<<8)|byte();if(!distance)break;offset=-int(distance);count=code>>4;count=count==5?byte()+8:count+3;}
        if(out.size()+count>expected||int(out.size())+offset<0)throw std::runtime_error("Invalid enemy sprite match");
        for(unsigned i=0;i<count;++i)out.push_back(out[out.size()+offset]);
    }
    if(out.size()!=expected)throw std::runtime_error("Enemy frame dimensions do not match data");return out;
}

bool explorerPs1Image(const std::filesystem::path& root,const std::string& name,unsigned& width,unsigned& height,std::vector<unsigned>& pixels){auto path=root/"GameData/PS1/Decoded"/(name+".rgba");if(!std::filesystem::exists(path))return false;auto data=explorerRead(path);auto d=[&](unsigned p){return unsigned(data[p])|(unsigned(data[p+1])<<8)|(unsigned(data[p+2])<<16)|(unsigned(data[p+3])<<24);};if(data.size()<12||std::string(data.begin(),data.begin()+4)!="RGBA")throw std::runtime_error("Invalid decoded PS1 still");auto w=d(4),h=d(8);if(!w||!h||w>2048||h>2048||data.size()!=12ull+w*h*4ull)throw std::runtime_error("Invalid PS1 still extent");width=w;height=h;pixels.resize(w*h);for(unsigned i=0;i<pixels.size();++i)pixels[i]=d(12+i*4);return true;}
int explorerPs1Track(const std::filesystem::path& root,const std::string& code){std::ifstream f(root/"GameData/PS1/level_music.txt");std::string level;int track;while(f>>level>>track)if(level==code&&track>=2&&track<=99)return track;return -1;}
std::string explorerPs1SfxBank(const std::filesystem::path& root,const std::string& code){std::ifstream f(root/"GameData/PS1/level_sfx.txt");std::string level,bank;while(f>>level>>bank)if(level==code&&std::filesystem::exists(root/"GameData/PS1/CD"/bank))return bank;return {};}

// Save states: each door's own progress (its cells are fixed by the map).
void ExplorerDoors::saveState(trilogy::coop::Writer& w)const{
 w.pod(unsigned(entries.size()));for(const auto& d:entries){w.pod(d.lock);w.pod(d.hold);w.pod(d.baseAttribute);w.pod(d.floor);w.pod(d.ceiling);w.pod(d.amount);w.pod(d.previous);w.pod(d.remaining);w.pod(d.target);w.pod(d.state);w.pod(d.step);w.pod(d.raised);w.pod(d.scripted);}
 w.pod(opened);w.pod(closed);
}
void ExplorerDoors::loadState(trilogy::coop::Reader& r){
 if(r.pod<unsigned>()!=entries.size())throw std::runtime_error("This save state is from a different map");
 for(auto& d:entries){d.lock=r.pod<unsigned>();d.hold=r.pod<unsigned>();d.baseAttribute=r.pod<unsigned>();d.floor=r.pod<int>();d.ceiling=r.pod<int>();d.amount=r.pod<float>();d.previous=r.pod<float>();d.remaining=r.pod<unsigned>();d.target=r.pod<bool>();d.state=r.pod<unsigned>();d.step=r.pod<unsigned>();d.raised=r.pod<unsigned>();d.scripted=r.pod<bool>();}
 opened=r.pod<unsigned>();closed=r.pod<unsigned>();
}
