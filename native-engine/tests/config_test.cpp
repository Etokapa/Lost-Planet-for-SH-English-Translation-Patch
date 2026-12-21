#include "core.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    (void)argc;auto path=std::filesystem::absolute(argv[0]).parent_path()/"test-data/config-roundtrip.json";
    lp::writeJson(path,{{"windowsSchemaVersion",1},{"unknown",123},{"playerId","ABCDEFGHIJKL"},{"display",{{"orientation","portrait"},{"fieldOfView",500},{"renderScale",9},{"msaa",3},{"sharpenStrength",-5},{"textureFilter","bad"}}}});
    auto config=lp::Config::load(path);check(config.orientation=="portrait"&&config.schema==3,"Migration overwrote user orientation");
    check(config.fieldOfView==120&&config.renderScale==4&&config.msaa==4&&config.sharpenStrength==0&&config.textureFilter=="nearest","Settings not validated");
    config.width=1280;config.height=720;config.fps=0;config.fieldOfView=88;config.textureFilter="bilinear";config.hudFilter="linear";config.fullscreen=true;config.monitor=1;config.save(path);
    auto again=lp::Config::load(path);check(again.width==1280&&again.height==720&&again.fps==0&&again.fieldOfView==88&&again.fullscreen&&again.monitor==1,"Display settings roundtrip failed");
    auto phone=again;phone.texturePacks={"hd"};phone.splitFill=true;phone.input["device"]="controller";phone.applyOriginalPhonePreset();
    check(phone.width==480&&phone.height==854&&!phone.fullscreen&&phone.fps==30&&phone.renderScale==1&&phone.msaa==0&&phone.sharpenStrength==0&&
        phone.fieldOfView==56&&phone.textureFilter=="nearest"&&phone.hudFilter=="nearest"&&phone.texturePacks.empty()&&!phone.splitFill&&
        phone.input["device"]=="controller","Original Phone preset display settings wrong or unrelated controls changed");
    phone.orientation="landscape-right";phone.applyOriginalPhonePreset();
    check(phone.width==854&&phone.height==480&&phone.orientation=="landscape-right","Original Phone preset flipped landscape orientation");
    for(int rate:{10,20}){phone.fps=rate;phone.save(path);check(lp::Config::load(path).fps==rate,"Low presentation FPS did not persist");
        lp::Clock clock;int ticks=0;for(int frame=0;frame<rate;++frame)ticks+=clock.advance(1.0/rate,8);
        check(ticks==30,"Presentation cap changed simulation tick rate");}
    auto displayBefore=again;again.width=2560;again.height=1440;again.fullscreen=false;again.monitor=2;again.refreshRate=240;
    again.input["device"]="controller";again.effectsVolume=27;again.testing.invincible=true;again.fieldOfView=99;
    again.restoreDisplayMode(displayBefore);
    check(again.width==1280&&again.height==720&&again.fullscreen&&again.monitor==1&&again.refreshRate==displayBefore.refreshRate,"Display-mode rollback did not restore the confirmed mode");
    check(again.input["device"]=="controller"&&again.effectsVolume==27&&again.testing.invincible&&again.fieldOfView==99,"Display rollback discarded unrelated input/audio/testing/FOV edits");
    auto pending=again;pending.width=3840;pending.height=2160;pending.monitor=9;pending.refreshRate=240;
    pending.input["device"]="keyboard";pending.effectsVolume=63;pending.testing.unlimitedAmmo=true;
    pending.save(path,&again);auto confirmed=lp::Config::load(path);
    check(confirmed.width==again.width&&confirmed.height==again.height&&confirmed.monitor==again.monitor&&confirmed.refreshRate==again.refreshRate,"An unrelated Save button persisted an unconfirmed display mode");
    check(confirmed.input["device"]=="keyboard"&&confirmed.effectsVolume==63&&confirmed.testing.unlimitedAmmo,"Pending-display safe save discarded unrelated settings");
    check(pending.width==3840&&pending.height==2160&&pending.monitor==9,"Safe save mutated the live display preview");
    check(again.textureFilter=="bilinear"&&again.hudFilter=="linear"&&lp::readJson(path)["unknown"]==123&&again.playerId=="ABCDEFGHIJKL","Save lost filters, unknown data or ID");
    lp::writeJson(path,{{"windowsSchemaVersion",999}});bool rejected=false;try{lp::Config::load(path);}catch(const std::exception&){rejected=true;}check(rejected&&lp::readJson(path)["windowsSchemaVersion"]==999,"Future config was overwritten");
    rejected=false;try{lp::Config{}.save(path);}catch(const std::exception&){rejected=true;}check(rejected&&lp::readJson(path)["windowsSchemaVersion"]==999,"Safe-mode save overwrote future configuration");
    auto before=lp::readJson(path);auto reset=lp::Config::reset(path);check(reset.width==854&&reset.height==480&&lp::Config::load(path).schema==3,"Explicit reset failed");
    bool backup=false;for(const auto& file:std::filesystem::directory_iterator(path.parent_path()))if(file.path().filename().string().starts_with(path.filename().string()+".backup-")&&lp::readJson(file.path())==before)backup=true;
    check(backup,"Reset discarded original settings instead of backing up");
    reset.playerId="ABCDEFGHIJKL";reset.refreshRate=144;reset.testing.debugMenu=true;reset.musicVolume=40;reset.effectsVolume=70;reset.muteAudio=true;reset.save(path);check(lp::Config::load(path).refreshRate==144,"Monitor refresh did not roundtrip");
    auto audio=lp::Config::load(path);check(audio.musicVolume==40&&audio.effectsVolume==70&&audio.muteAudio&&audio.testing.debugMenu&&!audio.testing.assisted(),"Audio/debug settings failed roundtrip or navigation marked a run assisted");
    check(lp::Config::reset(path).playerId=="ABCDEFGHIJKL","Reset changed player identity");
    auto networkConfig=lp::Config::load(path);networkConfig.onlineAddress="192.0.2.10:28020";networkConfig.onlineUpnp=false;networkConfig.friendlyFire=true;networkConfig.save(path);
    auto network=lp::Config::load(path);check(network.onlineAddress=="192.0.2.10:28020"&&!network.onlineUpnp&&network.friendlyFire&&!network.onlineLocalOnly,"Online preferences did not roundtrip");
    auto malformed=lp::readJson(path);malformed["windowsOnline"]["address"]="invalid\naddress";lp::writeJson(path,malformed);check(lp::Config::load(path).onlineAddress=="127.0.0.1:27020","Control characters in saved peer address were retained");
    std::cout<<"Native configuration migration, validation, unknown-field preservation and display roundtrip passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
