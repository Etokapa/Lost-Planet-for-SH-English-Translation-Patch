#include "native_protocol.hpp"
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){try{
    lp::NativeHello host;host.engine=std::string(64,'a');host.assets=std::string(64,'b');host.mode="coop";host.role=1;host.playerId="PLAYER123456";
    auto guest=host;guest.role=2;guest.playerId="PLAYER234567";
    lp::compatibleHello(host,lp::decodeHello(lp::encodeHello(guest)));
    auto hello=lp::encodeMessage({lp::MessageType::Hello,lp::encodeHello(host)});lp::NativeFramer framer;std::vector<lp::NativeMessage> received;
    for(auto byte:hello){auto messages=framer.feed(std::span<const unsigned char>(&byte,1),1);received.insert(received.end(),messages.begin(),messages.end());}
    check(received.size()==1&&received[0].type==lp::MessageType::Hello,"Fragmented hello failed");
    auto ping=lp::encodeMessage({lp::MessageType::Ping,123});auto all=ping;all.insert(all.end(),ping.begin(),ping.end());check(framer.feed(all,2).size()==2,"Coalesced frames lost order");
    for(const auto& bytes:std::vector<std::vector<unsigned char>>{{0,0,0,0},{0,16,0,1},{0,0,0,2,255,0}}){bool rejected=false;try{lp::NativeFramer bad;bad.feed(bytes,0);}catch(const std::exception&){rejected=true;}check(rejected,"Malformed native frame accepted");}
    lp::NativeFramer stalled;std::array<unsigned char,1> one{};stalled.feed(one,0);bool rejected=false;try{stalled.checkTimeout(11);}catch(const std::exception&){rejected=true;}check(rejected,"Partial native frame never expired");
    auto changed=guest;changed.engine[0]='f';rejected=false;try{lp::compatibleHello(host,changed);}catch(const std::exception&){rejected=true;}check(rejected,"Mismatched engine admitted");
    changed=guest;changed.assets[0]='f';rejected=false;try{lp::compatibleHello(host,changed);}catch(const std::exception&){rejected=true;}check(rejected,"Mismatched gameplay assets admitted");
    auto input=lp::decodeInput(lp::encodeInput(1,{1,-1,.5,lp::Attack,lp::Pickup,.2},true));check(input.sequence==1&&input.input.pressed==lp::Pickup&&input.typeB,"Input frame changed");
    auto invalid=lp::encodeInput(2,{2,0,0},false);rejected=false;try{lp::decodeInput(invalid);}catch(const std::exception&){rejected=true;}check(rejected,"Unbounded guest movement accepted");
    std::vector<unsigned char> data(2*1024*1024+13);for(size_t i=0;i<data.size();i++)data[i]=static_cast<unsigned char>(i*31);
    auto chunks=lp::checkpointMessages(1,data);lp::CheckpointAssembler assembler;std::optional<std::vector<unsigned char>> result;
    for(const auto& chunk:chunks){check(lp::encodeMessage(chunk).size()<=lp::maxNativeFrame+4,"Chunk exceeded realtime framing limit");result=assembler.append(chunk.body,1);}
    check(result&&*result==data,"Checkpoint chunk roundtrip changed bytes");
    lp::CheckpointAssembler outOfOrder;rejected=false;try{outOfOrder.append(chunks[1].body,0);}catch(const std::exception&){rejected=true;}check(rejected,"Out-of-order checkpoint accepted");
    lp::CheckpointAssembler timeout;timeout.append(chunks[0].body,0);rejected=false;try{timeout.checkTimeout(11);}catch(const std::exception&){rejected=true;}check(rejected,"Incomplete checkpoint never expired");
    std::cout<<"Native framing, fragmentation/order, limits, version/assets, inputs and chunked checkpoints passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
