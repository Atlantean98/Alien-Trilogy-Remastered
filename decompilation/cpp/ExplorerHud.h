#pragma once
#include "ExplorerEnemies.h"
#include "ExplorerAssets.h"
#include <cmath>
class ExplorerHud {
public:
    struct NetworkState {unsigned selected{},mode{},group{},program{},ammo{},reloadTicks{},trackerFrame{},trackerTicks{},trackerPause{},trackerHold{};bool flameActive{};unsigned char unused{};unsigned short opened[5]{};};   // (unused: no padding, so a saved state is the same bytes every time)
    NetworkState networkState()const;void networkState(const NetworkState&);
    void load(trilogy::original::PlayerControlMemory,const std::filesystem::path&,bool alien=false);
    void tick(bool rapidFire=false);void fire(bool consume=true);void reload();void stopFiring();
    bool canSecondary()const{return !reloadTicks&&!switchStage&&mode==0;}
    void secondaryFire(){if(selectedWeapon==2)animation(3);}
    bool canFire()const{return ammo&&!reloadTicks&&!switchStage&&(mode==0||selectedWeapon==4);}
    float flameGain()const{return flameApplied/12287.f;}   // the flame loop's volume, 0 once it has faded out
    std::vector<unsigned> takeSounds(){std::vector<unsigned> result;result.swap(soundCues);return result;}
    bool select(unsigned weapon);bool cycle(int direction=1);bool owns(unsigned weapon)const;
    // The player's own switch. With the original weapon switch (Options) the gun drops out of view first, as the original's
    // weapon states 4 and 5: down 16 lines (of 240) a tick to 128, the swap, then back up 16 a tick; no firing meanwhile.
    bool choose(unsigned weapon);bool animatedSwitch=false;bool switching()const{return switchStage!=0;}
    double switchDrop(double alpha=1)const{return previousSwitchOffset+(double(switchOffset)-previousSwitchOffset)*alpha;}
    void syncAmmo();unsigned selected()const{return selectedWeapon;}
    unsigned reserve()const;unsigned fireSound()const;unsigned reloadSound()const;
    const wchar_t* weaponName()const;
    const ExplorerSprite& tracker()const{return trackerFrames[trackerFrame];}
    int trackerSound(unsigned movingContacts);
    static bool onTracker(const std::array<double,2>& point){return std::abs(point[0])<=39&&std::abs(point[1])<=31;}
    bool takeTrackerPing(){bool value=trackerPing;trackerPing=false;return value;}
    static std::vector<std::array<double,2>> contacts(trilogy::original::PlayerControlMemory,std::span<const unsigned>,const trilogy::original::Vec3s&,int yaw);
    unsigned trackerFrame{},trackerTicks{},trackerPause{},trackerHold{};bool trackerPing=false;
    const ExplorerSprite& weapon();
    // Development: every frame of the selected weapon's animations (its animation table walked), decoded.
    std::vector<const ExplorerSprite*> weaponFrames();
    const ExplorerSprite& status();
    unsigned statusPixels{},statusAmmo{},statusHealth{},statusArmor{};unsigned ammo=99,reloadTicks=0;
    // Options > Reload: Keep rounds (issue 42): a reload tops the clip up instead of throwing the rest away; the rounds a
    // spare clip has left after that wait, opened, for the next reload (one per weapon; a new level starts them empty)
    bool keepRounds=false;std::array<unsigned short,5> opened{};
private:
    trilogy::original::PlayerControlMemory m{};ExplorerChunks chunks;std::vector<unsigned char> palette;
    std::vector<unsigned char> statusIndices,statusPalette;ExplorerTextures statusArt;ExplorerSprite statusImage;
    std::array<ExplorerSprite,8> trackerFrames;
    std::filesystem::path assetRoot;unsigned selectedWeapon{},table=0x9ce14,mode{},group{},program{};
    std::vector<unsigned> soundCues;bool flameActive=false;unsigned flameHold=0,flameVolume=0,flameApplied=0;void captureSound();unsigned switchStage=0,switchOffset=0,previousSwitchOffset=0,pendingWeapon=0;   // flameHold/Volume/Applied: the PS1's channel 0 (0x8009a0dc), the flame's sound 11 held then faded
    unsigned ammoAddress()const;unsigned reserveAddress()const;std::map<unsigned,ExplorerSprite> cache;void animation(unsigned);
};
