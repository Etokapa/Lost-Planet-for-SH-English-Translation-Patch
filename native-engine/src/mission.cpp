#include "mission.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

namespace lp {
namespace {
class Reader {
    std::span<const unsigned char> bytes_; size_t offset_{};
public:
    explicit Reader(std::span<const unsigned char> bytes):bytes_(bytes){}
    unsigned u16(){require(2);unsigned n=(bytes_[offset_]<<8)|bytes_[offset_+1];offset_+=2;return n;}
    int i16(){auto n=u16();return n>=32768?static_cast<int>(n)-65536:static_cast<int>(n);}
    std::uint32_t u32(){auto a=u16();return (a<<16)|u16();}
    size_t count16(size_t recordBytes=1){int n=i16();if(n<0)fail("Negative record count");require(static_cast<size_t>(n)*recordBytes);return static_cast<size_t>(n);}
    size_t count32(size_t recordBytes=1){auto n=u32();if(n>1000000)fail("Excessive record count");require(static_cast<size_t>(n)*recordBytes);return n;}
    Vec3 vector(){double x=i16(),y=i16(),z=i16();return {x,y,z};}
    Vec3 missionVector(){auto v=vector();v.z=-v.z;return v;}
    std::string text(){
        auto size=u16();require(size);auto p=reinterpret_cast<const char*>(bytes_.data()+offset_);offset_+=size;
        if(!size)return {};
        int n=MultiByteToWideChar(932,MB_ERR_INVALID_CHARS,p,static_cast<int>(size),nullptr,0);
        if(!n)fail("Invalid CP932 event text");
        std::wstring wide(n,L'\0');MultiByteToWideChar(932,MB_ERR_INVALID_CHARS,p,static_cast<int>(size),wide.data(),n);
        int utf8=WideCharToMultiByte(CP_UTF8,0,wide.data(),n,nullptr,0,nullptr,nullptr);
        std::string result(utf8,'\0');WideCharToMultiByte(CP_UTF8,0,wide.data(),n,result.data(),utf8,nullptr,nullptr);return result;
    }
    void end(){if(offset_!=bytes_.size())fail("Unexpected trailing data");}
    [[noreturn]] void fail(const char* message)const{throw std::runtime_error(std::string(message)+" at byte "+std::to_string(offset_));}
    void require(size_t count)const{if(count>bytes_.size()-offset_)fail("Truncated binary resource");}
};
double cross2(double ax,double az,double bx,double bz){return ax*bz-az*bx;}
}
std::vector<unsigned char> readBinary(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);if(!file)throw std::runtime_error("Cannot read "+path.string());
    return {(std::istreambuf_iterator<char>(file)),{}};
}
const Json& assetByKey(const Json& entries,const std::string& key){
    for(const auto& item:entries)if(item.at("key")==key)return item;
    throw std::runtime_error("Missing converted asset: "+key);
}
Mission Mission::decode(std::span<const unsigned char> bytes){
    Reader r(bytes);Mission m;
    if(r.u32()!=1280332885)r.fail("Invalid MDT magic");
    m.version=static_cast<int>(r.u32());if(m.version!=100&&m.version!=200)r.fail("Unsupported MDT version");
    m.goal=r.missionVector();m.lens=r.i16()!=0;m.snow=r.i16()!=0;m.footOffset=r.i16();
    m.clearColor=r.u32();m.fogColor=r.u32();m.fogStart=r.i16();m.fogEnd=r.i16();m.music=r.i16();m.map=r.i16();
    for(auto& v:m.scoring)v=r.i16();
    m.spawn=r.missionVector();m.yaw=r.i16();m.life=r.i16();m.heat=r.i16();
    for(auto& w:m.weapons){w.type=r.i16();w.rounds=r.i16();}m.grenades=r.i16();
    m.pickups.resize(r.count16(10));for(auto& w:m.pickups){w.type=r.i16();w.position=r.missionVector();w.rounds=r.i16();}
    m.vehicles.resize(r.count16(18));for(auto& v:m.vehicles){
        v.type=r.i16();v.life=r.i16();v.heat=r.i16();v.position=r.missionVector();v.yaw=r.i16();v.event=r.i16();v.flags=r.i16();}
    m.objects.resize(r.count16(m.version==200?16:14));for(auto& o:m.objects){
        o.type=r.i16();o.position=r.missionVector();o.range=r.i16();o.enabled=r.i16();o.event=r.i16();if(m.version==200)o.army=r.i16();}
    m.enemies.resize(r.count16(m.version==200?60:56));for(auto& e:m.enemies){
        e.type=r.i16();e.life=r.i16();e.speed=r.i16();for(auto& power:e.power)power=r.i16();
        e.defence=r.i16();e.heat=r.i16();e.routine=r.i16();e.enabled=r.i16();
        e.range=r.i16();e.minHeight=r.i16();e.maxHeight=r.i16();e.path=r.i16();
        e.cycleOffset=r.i16();e.cycle=r.i16();e.spare=r.i16();e.parent=r.i16();
        e.position=r.missionVector();e.yaw=r.i16();e.direction=r.i16();e.movement=r.i16();
        e.weapon=r.i16();e.forward=r.i16();e.reserved=r.i16();e.key=r.i16();
        if(m.version==200){e.number=r.i16();e.grenades=r.i16();}
    }
    m.events.resize(r.count16(20));for(auto& e:m.events){e.number=r.i16();e.type=r.i16();for(auto& p:e.parameters)p=r.i16();e.next=r.i16();e.text=r.text();}
    m.triggers.resize(r.count16(20));for(auto& t:m.triggers){t.event=r.i16();t.area=r.i16();t.type=r.i16();for(auto& p:t.parameters)p=r.i16();t.lifetime=r.i16();}
    r.end();return m;
}
CollisionWorld CollisionWorld::decode(std::span<const unsigned char> bytes){
    Reader r(bytes);CollisionWorld world;if(r.u32()!=1280329028)r.fail("Invalid ELV magic");if(r.u32()!=109)r.fail("Unsupported ELV version");
    for(auto& layer:world.layers){layer.resize(r.count32(60));for(auto& t:layer){
        t.flags=static_cast<int>(r.u32());for(int i=0;i<3;i++){t.vertices[i]=r.vector();t.expanded[i]=r.vector();}
        t.normal=r.vector();r.i16();t.minimum=r.vector();t.maximum=r.vector();}}
    world.paths.resize(r.count32(4));for(auto& p:world.paths){p.index=r.i16();p.segments.resize(r.count16(20));for(auto& s:p.segments){s.from=r.missionVector();s.to=r.missionVector();s.normal=r.vector();s.flags=r.i16();}}
    world.points.resize(r.count32(16));for(auto& p:world.points){p.index=r.i16();p.position=r.missionVector();p.normal=r.vector();p.flags=r.i16();}
    world.areas.resize(r.count32(24));for(auto& a:world.areas){a.index=r.i16();a.flags=r.i16();for(auto& v:a.corners){v.x=r.i16();v.z=-r.i16();}a.minY=r.i16();a.maxY=r.i16();}
    r.end();return world;
}
std::optional<double> CollisionWorld::ground(Vec3 p,double ceiling)const{
    std::optional<double> result;
    for(const auto& t:layers[0]){
        if(p.x<t.minimum.x||p.x>t.maximum.x||p.z<t.minimum.z||p.z>t.maximum.z)continue;
        auto a=t.vertices[0],b=t.vertices[1],c=t.vertices[2];
        double determinant=cross2(b.x-a.x,b.z-a.z,c.x-a.x,c.z-a.z);if(std::abs(determinant)<0.001)continue;
        double u=cross2(p.x-a.x,p.z-a.z,c.x-a.x,c.z-a.z)/determinant;
        double v=cross2(b.x-a.x,b.z-a.z,p.x-a.x,p.z-a.z)/determinant;
        if(u<-.00001||v<-.00001||u+v>1.00001)continue;
        double height=a.y+u*(b.y-a.y)+v*(c.y-a.y);
        if(height<=ceiling&&(!result||height>*result))result=height;
    }return result;
}
std::optional<double> CollisionWorld::raycast(Vec3 from,Vec3 to,std::uint32_t layerMask)const{
    auto sub=[](Vec3 a,Vec3 b){return Vec3{a.x-b.x,a.y-b.y,a.z-b.z};};
    auto cross=[](Vec3 a,Vec3 b){return Vec3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
    auto dot=[](Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};
    Vec3 direction=sub(to,from);std::optional<double> nearest;
    Vec3 minimum{std::min(from.x,to.x)-.001,std::min(from.y,to.y)-.001,std::min(from.z,to.z)-.001};
    Vec3 maximum{std::max(from.x,to.x)+.001,std::max(from.y,to.y)+.001,std::max(from.z,to.z)+.001};
    // Camera uses visible walls and terrain, not invisible player-only barriers.
    for(int layer=0;layer<5;layer++)if(layerMask&(1u<<layer))for(const auto& triangle:layers[layer]){
        // Avoid running the triangle intersection for the whole map on every
        // bullet, AI sight line and camera query. Preserve the exact narrow phase.
        if(maximum.x<triangle.minimum.x||minimum.x>triangle.maximum.x||maximum.y<triangle.minimum.y||minimum.y>triangle.maximum.y||maximum.z<triangle.minimum.z||minimum.z>triangle.maximum.z)continue;
        auto a=triangle.vertices[0],edge1=sub(triangle.vertices[1],a),edge2=sub(triangle.vertices[2],a);
        auto h=cross(direction,edge2);double determinant=dot(edge1,h);if(std::abs(determinant)<.000001)continue;
        double inverse=1/determinant;auto s=sub(from,a);double u=inverse*dot(s,h);if(u<0||u>1)continue;
        auto q=cross(s,edge1);double v=inverse*dot(direction,q);if(v<0||u+v>1)continue;
        double fraction=inverse*dot(edge2,q);if(fraction>=0&&fraction<=1&&(!nearest||fraction<*nearest))nearest=fraction;
    }return nearest;
}
Vec3 CollisionWorld::move(Vec3 from,Vec3 delta,double radius,double height,bool allowFall,std::uint32_t layerMask,bool followGround)const{
    // Several small substeps prevent tunnelling through narrow wall triangles.
    int count=std::max(1,static_cast<int>(std::ceil(std::hypot(delta.x,delta.z)/std::max(1.0,radius*.5))));
    Vec3 p=from;
    for(int step=0;step<count;step++){
        Vec3 next{p.x+delta.x/count,p.y,p.z+delta.z/count};
        for(int layer=2;layer<5;layer++)if(layerMask&(1u<<layer))for(const auto& t:layers[layer]){
            if(next.y+height<t.minimum.y||next.y+5>t.maximum.y)continue;
            if(next.x+radius<t.minimum.x||next.x-radius>t.maximum.x||next.z+radius<t.minimum.z||next.z-radius>t.maximum.z)continue;
            // Horizontal cylinder against the triangle's section at body height.
            double y=std::clamp(next.y+height*.5,t.minimum.y+.01,t.maximum.y-.01);
            std::vector<Vec3> section;
            for(int edge=0;edge<3;edge++){
                auto a=t.vertices[edge],b=t.vertices[(edge+1)%3];
                if((a.y<=y&&b.y>y)||(b.y<=y&&a.y>y)){double s=(y-a.y)/(b.y-a.y);section.push_back({a.x+s*(b.x-a.x),y,a.z+s*(b.z-a.z)});}}
            if(section.size()!=2)continue;
            auto a=section[0],b=section[1];double dx=b.x-a.x,dz=b.z-a.z,length=dx*dx+dz*dz;if(length<.001)continue;
            double along=std::clamp(((next.x-a.x)*dx+(next.z-a.z)*dz)/length,0.0,1.0);
            double nx=next.x-a.x-dx*along,nz=next.z-a.z-dz*along,d=std::hypot(nx,nz);
            if(d<radius){if(d<.0001){nx=p.x-a.x-dx*along;nz=p.z-a.z-dz*along;d=std::hypot(nx,nz);}
                if(d>.0001){next.x+=nx/d*(radius-d);next.z+=nz/d*(radius-d);}}
        }
        if(!followGround){p=next;continue;}
        auto floor=ground(next,p.y+150);
        if(floor){if(!allowFall||*floor>p.y)next.y=*floor;p=next;}
        else if(allowFall)p=next;
    }return p;
}
void Explorer::reset(const Mission& mission,const CollisionWorld& world){
    position=mission.spawn;if(auto y=world.ground(position,32767))position.y=*y;
    previous=attempted=position;yaw=(180-mission.yaw)*3.141592653589793/180;previousYaw=yaw;
    grounded=world.ground(position,position.y+1).has_value();velocityY=0;quickTurnState={};
}
void Explorer::turn(double input,bool quickTurn,bool vehicle){
    if(quickTurnState.active&&quickTurnState.vehicle!=vehicle)quickTurnState={};
    if(quickTurn)quickTurnState.request(yaw,vehicle);
    yaw-=input*1.8*tickSeconds;quickTurnState.advance(yaw);
}
void Explorer::tick(const CollisionWorld& world,double forward,double right,double turn,bool quickTurn,bool solveVertical){
    previous=position;previousYaw=yaw;this->turn(turn,quickTurn);
    double magnitude=std::hypot(forward,right);if(magnitude>1){forward/=magnitude;right/=magnitude;}
    // Original walking speed: 80 units / 100 ms (backwards: 65).
    double speed=forward<0?650:800;
    // Screen-right is local -X in the original Rz(180) camera basis.
    Vec3 delta{(std::sin(yaw)*forward-std::cos(yaw)*right)*speed*tickSeconds,0,
               (-std::cos(yaw)*forward-std::sin(yaw)*right)*speed*tickSeconds};
    attempted={position.x+delta.x,position.y,position.z+delta.z};
    position=world.move(position,delta,35,160,true,CollisionWorld::playerBodyLayers,solveVertical);
    if(!solveVertical)return;
    auto floor=world.ground(position,position.y+1);
    if(floor&&position.y-*floor<1&&velocityY<=0){position.y=*floor;velocityY=0;grounded=true;}
    else{grounded=false;velocityY=std::max(-1000.0,velocityY-5000*tickSeconds);double nextY=position.y+velocityY*tickSeconds;
        if(velocityY>0){auto from=position,to=position;from.y+=160;to.y=nextY+160;if(auto ceiling=world.raycast(from,to)){nextY=position.y+(nextY-position.y)*(*ceiling);velocityY=0;}}
        if(floor&&nextY<=*floor){position.y=*floor;velocityY=0;grounded=true;}else position.y=nextY;}
}
}
