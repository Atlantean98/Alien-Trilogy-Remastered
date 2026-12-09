#pragma once
// Host asset/display adapters; these are not counted as recovered routines.
#include "PlayerControl.h"
#include <filesystem>
#include <functional>
#include <array>
#include <map>
#include <string>
#include <vector>
using ExplorerChunks=std::map<std::string,std::vector<unsigned char>>;
ExplorerChunks explorerChunks(const std::filesystem::path&);
std::vector<unsigned char> explorerRead(const std::filesystem::path&);
struct ExplorerTextureRect {unsigned page{},x{},y{},width{},height{};};
class ExplorerTextures {
public:
    void load(const std::filesystem::path&,int transparentIndex=-1);
    ExplorerTextures()=default;ExplorerTextures(const ExplorerTextures&)=default;ExplorerTextures& operator=(const ExplorerTextures&)=default;
    ~ExplorerTextures();   // lets go of its pages' HD images (ExplorerHdTextures.h)
    const ExplorerTextureRect* rect(unsigned index)const{return index<rects.size()?&rects[index]:nullptr;}
    unsigned pixel(unsigned page,int x,int y)const;
    std::vector<ExplorerTextureRect> rects;
    std::map<unsigned,std::vector<unsigned>> pages;
};
// state follows the PlayStation's door tasks (0x80022920 closed, 0x80022b18 opening, 0x800227bc holding, 0x80022838 open and
// waiting, 0x800229b0 closing); step is the task's travel count and raised the cells' ceiling above the floor, in 32s.
struct ExplorerDoor {unsigned record{},cell{},rotation{},lock{},hold{},baseAttribute{};int x{},z{},floor{},ceiling{};float amount{},previous{};unsigned remaining{};bool target{};std::vector<unsigned> cells;
    enum State:unsigned{Closed,Opening,Holding,Waiting,Closing};unsigned state{},step{},raised{},steps{30},gx{},gz{};
    bool scripted{};   // Survival's spawn doors: target and remaining are set from outside, no counters
};
namespace trilogy::coop {struct Writer;struct Reader;}
class ExplorerDoors {
public:
    void load(trilogy::original::PlayerControlMemory,int travel=1376);
    void tick(trilogy::original::PlayerControlMemory,int playerX,int playerZ,const std::function<bool(const ExplorerDoor&)>& extra={});
    void open(trilogy::original::PlayerControlMemory,unsigned index);   // a closed door whose counter is full starts opening now
    std::function<void(unsigned sound,const ExplorerDoor&)> sound;   // 0x2a starting, 0x2b stopping
    std::vector<ExplorerDoor> entries;unsigned opened{},closed{};
    void saveState(trilogy::coop::Writer&)const;void loadState(trilogy::coop::Reader&);   // save states (ExplorerSaveState.h)
};

std::vector<unsigned char> explorerDecodeFrame(const std::vector<unsigned char>&,unsigned,unsigned);

bool explorerPs1Image(const std::filesystem::path& root,const std::string& name,unsigned& width,unsigned& height,std::vector<unsigned>& pixels);
int explorerPs1Track(const std::filesystem::path& root,const std::string& code);
std::string explorerPs1SfxBank(const std::filesystem::path& root,const std::string& code);
