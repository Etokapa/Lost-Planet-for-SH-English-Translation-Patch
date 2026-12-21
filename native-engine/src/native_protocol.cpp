#include "native_protocol.hpp"
#include <algorithm>
#include <cmath>
namespace lp {
namespace {
bool messageType(unsigned char value){switch(static_cast<MessageType>(value)){case MessageType::Input:case MessageType::Snapshot:case MessageType::Event:case MessageType::Checkpoint:case MessageType::Ping:case MessageType::Pong:case MessageType::Disconnect:case MessageType::Start:case MessageType::Ready:case MessageType::Selector:case MessageType::Hello:return true;}return false;}
bool digest(const std::string& text){return text.size()==64&&std::all_of(text.begin(),text.end(),[](char c){return (c>='a'&&c<='f')||(c>='0'&&c<='9');});}
std::uint64_t unsignedValue(const Json& value){if(!value.is_number_unsigned()&&!value.is_number_integer())throw std::runtime_error("Unsigned protocol value required");if(value.is_number_integer()&&!value.is_number_unsigned()&&value.get<std::int64_t>()<0)throw std::runtime_error("Negative protocol value");return value.get<std::uint64_t>();}
}
std::vector<unsigned char> encodeMessage(const NativeMessage& message){
    if(!messageType(static_cast<unsigned char>(message.type)))throw std::runtime_error("Unknown native message");auto body=Json::to_cbor(message.body);size_t length=body.size()+1;
    if(length>maxNativeFrame)throw std::runtime_error("Native realtime frame exceeds 1 MiB");std::vector<unsigned char> result(length+4);
    for(int i=0;i<4;i++)result[i]=static_cast<unsigned char>(length>>(24-i*8));result[4]=static_cast<unsigned char>(message.type);std::copy(body.begin(),body.end(),result.begin()+5);return result;
}
std::vector<NativeMessage> NativeFramer::feed(std::span<const unsigned char> bytes,double now){
    checkTimeout(now);if(bytes.size()>maxNativeFrame+4)throw std::runtime_error("Native receive batch exceeds limit");
    if(buffer_.empty()&&!bytes.empty())started_=now;buffer_.insert(buffer_.end(),bytes.begin(),bytes.end());std::vector<NativeMessage> result;size_t offset=0;
    while(buffer_.size()-offset>=4){std::uint32_t length=0;for(int i=0;i<4;i++)length=(length<<8)|buffer_[offset+i];
        if(length<2||length>maxNativeFrame)throw std::runtime_error("Malformed native length prefix");
        if(buffer_.size()-offset>=5&&!messageType(buffer_[offset+4]))throw std::runtime_error("Unknown native message type");
        if(buffer_.size()-offset<length+4)break;
        auto body=std::span<const unsigned char>(buffer_).subspan(offset+5,length-1);result.push_back({static_cast<MessageType>(buffer_[offset+4]),decodeBoundedCbor(body),now,length+4});offset+=length+4;started_=now;
        if(result.size()>128)throw std::runtime_error("Native receive message count exceeds limit");
    }
    if(offset)buffer_.erase(buffer_.begin(),buffer_.begin()+offset);if(buffer_.size()>maxNativeFrame+4)throw std::runtime_error("Native receive buffer limit");return result;
}
void NativeFramer::checkTimeout(double now)const{if(!buffer_.empty()&&now-started_>10)throw std::runtime_error("Incomplete native message timed out");}
Json encodeHello(const NativeHello& hello){return {{"magic","LPSW"},{"version",hello.version},{"state",nativeStateVersion},{"engine",hello.engine},{"assets",hello.assets},{"mode",hello.mode},{"role",hello.role},{"playerId",hello.playerId}};}
NativeHello decodeHello(const Json& body){
    if(body.at("magic")!="LPSW"||body.at("version")!=nativeProtocolVersion||body.at("state")!=nativeStateVersion)throw std::runtime_error("Incompatible native engine/protocol version");
    NativeHello hello;hello.engine=body.at("engine");hello.assets=body.at("assets");hello.mode=body.at("mode");hello.role=body.at("role");hello.playerId=body.at("playerId");
    if(!digest(hello.engine)||!digest(hello.assets)||(hello.mode!="coop"&&hello.mode!="versus")||(hello.role!=1&&hello.role!=2)||hello.playerId.size()!=12||
        !std::all_of(hello.playerId.begin(),hello.playerId.end(),[](unsigned char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');}))throw std::runtime_error("Malformed native hello");return hello;
}
void compatibleHello(const NativeHello& local,const NativeHello& peer){
    if(local.version!=peer.version||local.engine!=peer.engine)throw std::runtime_error("Build mismatch: both testers need the same Windows executable");
    if(local.assets!=peer.assets)throw std::runtime_error("Gameplay asset mismatch: use matching game data");
    if(local.mode!=peer.mode||local.role==peer.role)throw std::runtime_error("Native game mode/host-client role mismatch");
}
Json encodeInput(std::uint64_t sequence,const CampaignInput& input,bool typeB){return Json::array({sequence,input.forward,input.right,input.turn,input.pitch,input.held,input.pressed,typeB});}
RemoteInput decodeInput(const Json& body){
    if(!body.is_array()||body.size()!=8)throw std::runtime_error("Invalid native input record");RemoteInput result;result.sequence=unsignedValue(body[0]);if(!result.sequence)throw std::runtime_error("Input sequence starts at one");
    result.input.forward=body[1];result.input.right=body[2];result.input.turn=body[3];result.input.pitch=body[4];
    for(double value:{result.input.forward,result.input.right,result.input.turn,result.input.pitch})if(!std::isfinite(value)||value< -1||value>1)throw std::runtime_error("Input axis outside valid range");
    auto held=unsignedValue(body[5]),pressed=unsignedValue(body[6]);if((held|pressed)>=(1u<<19))throw std::runtime_error("Unknown input action bits");
    result.input.held=static_cast<std::uint32_t>(held);result.input.pressed=static_cast<std::uint32_t>(pressed);result.typeB=body[7].get<bool>();return result;
}
std::vector<NativeMessage> checkpointMessages(std::uint64_t id,std::span<const unsigned char> bytes){
    if(!id||bytes.empty()||bytes.size()>maxNativeCheckpoint)throw std::runtime_error("Checkpoint exceeds native limit");auto hash=sha256(bytes);std::vector<NativeMessage> messages;
    for(size_t offset=0;offset<bytes.size();offset+=512*1024){auto count=std::min<size_t>(512*1024,bytes.size()-offset);auto chunk=Json::binary(std::vector<unsigned char>(bytes.begin()+offset,bytes.begin()+offset+count));
        messages.push_back({MessageType::Checkpoint,Json::array({id,bytes.size(),offset,chunk,hash})});}return messages;
}
std::optional<std::vector<unsigned char>> CheckpointAssembler::append(const Json& body,double now){
    checkTimeout(now);if(!body.is_array()||body.size()!=5||!body[3].is_binary())throw std::runtime_error("Invalid checkpoint chunk");
    auto id=unsignedValue(body[0]),total=unsignedValue(body[1]),offset=unsignedValue(body[2]);auto hash=body[4].get<std::string>();const auto& chunk=body[3].get_binary();
    if(!id||total==0||total>maxNativeCheckpoint||chunk.empty()||chunk.size()>512*1024||!digest(hash))throw std::runtime_error("Checkpoint chunk bounds invalid");
    if(offset==0){if(id<=completed_||(total_&&id<=id_))throw std::runtime_error("Repeated/stale checkpoint");id_=id;total_=static_cast<size_t>(total);hash_=hash;buffer_.clear();buffer_.reserve(total_);started_=now;}
    if(id!=id_||total!=total_||hash!=hash_||offset!=buffer_.size()||chunk.size()>total_-buffer_.size())throw std::runtime_error("Stale/overlapping/out-of-order checkpoint chunk");
    buffer_.insert(buffer_.end(),chunk.begin(),chunk.end());if(buffer_.size()!=total_)return {};
    if(sha256(buffer_)!=hash_)throw std::runtime_error("Checkpoint checksum mismatch");completed_=id_;total_=0;id_=0;return std::exchange(buffer_,{});
}
void CheckpointAssembler::checkTimeout(double now)const{if(total_&&now-started_>10)throw std::runtime_error("Checkpoint transfer timed out");}
}
