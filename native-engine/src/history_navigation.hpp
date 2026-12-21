#pragma once
#include "campaign.hpp"
#include "locale.hpp"
#include <cctype>
#include <string_view>
#include <utility>

namespace lp {
inline std::string historyLower(std::string text){for(char& c:text)if(static_cast<unsigned char>(c)<128)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return text;}
inline bool historySearch(const std::string& text,const std::string& query){
    auto lower=historyLower(text);bool includes=false,matched=false;size_t start=0;
    while(start<query.size()){
        auto end=query.find(',',start);if(end==std::string::npos)end=query.size();auto token=historyLower(query.substr(start,end-start));
        auto first=token.find_first_not_of(" \t"),last=token.find_last_not_of(" \t");
        if(first!=std::string::npos){token=token.substr(first,last-first+1);bool exclude=token.front()=='-';if(exclude)token.erase(0,1);
            if(!token.empty()){bool found=lower.find(token)!=std::string::npos;if(exclude&&found)return false;if(!exclude){includes=true;matched|=found;}}}
        start=end+1;
    }
    return !includes||matched;
}
inline const char* historyModeName(const std::string& mode){if(mode=="coop")return tr("Co-op");if(mode=="versus")return tr("Versus");if(mode=="training")return tr("Training");return tr("Unknown mode");}
inline const char* historyOutcomeName(const std::string& outcome){
    if(outcome=="complete")return tr("Complete");if(outcome=="failed")return tr("Failed");if(outcome=="win")return tr("Win");if(outcome=="loss")return tr("Loss");if(outcome=="draw")return tr("Draw");return tr("Unknown outcome");
}
struct HistoryNavigation {
    int mode{},selection{},detailPage{},pageDelta{};bool details{},editing{};std::uint32_t pending{};std::string query;
    void reset(){mode=selection=detailPage=pageDelta=0;details=editing=false;pending=0;query.clear();}
    std::vector<int> filtered(const Json& records)const{
        static constexpr const char* modes[]{"all","coop","versus","training"};std::vector<int> rows;
        for(int i=0;i<static_cast<int>(records.size());i++){const auto& record=records[i];auto recordMode=record.at("mode").get<std::string>();if(mode&&recordMode!=modes[mode])continue;
            auto outcome=record.at("outcome").get<std::string>();auto searchable=recordMode+" "+record.at("mission").get<std::string>()+" "+outcome+" "+record.at("utc").get<std::string>()+" "+historyModeName(recordMode)+" "+historyOutcomeName(outcome);
            if(historySearch(searchable,query))rows.push_back(i);
        }return rows;
    }
    void setMode(int value){mode=(value+4)%4;selection=detailPage=0;details=false;}
    void changedQuery(){selection=detailPage=0;details=false;}
    void append(std::string_view text){
        for(size_t start=0;start<text.size();){size_t count=1;while(start+count<text.size()&&(static_cast<unsigned char>(text[start+count])&0xc0)==0x80)++count;
            if(query.size()+count>128)break;if(static_cast<unsigned char>(text[start])>=32)query.append(text.substr(start,count));start+=count;}
        changedQuery();
    }
    void erase(){if(!query.empty()){auto end=query.size()-1;while(end&&(static_cast<unsigned char>(query[end])&0xc0)==0x80)--end;query.resize(end);changedQuery();}}
    bool input(std::uint32_t keys,const Json& records,int perPage,int detailPages){
        if(keys&Back){if(editing)editing=false;else if(details){details=false;detailPage=0;}else return false;return true;}
        if(editing){pageDelta=0;if(keys&(Confirm|Attack))editing=false;return true;}
        int horizontal=(keys&2?1:0)-(keys&1?1:0),vertical=(keys&8?1:0)-(keys&4?1:0);
        if(details){detailPage=std::clamp(detailPage+horizontal+std::exchange(pageDelta,0)+(keys&(Confirm|Attack)?1:0),0,std::max(0,detailPages-1));return true;}
        if(horizontal)setMode(mode+horizontal);
        auto rows=filtered(records);int count=static_cast<int>(rows.size());selection=std::clamp(selection,0,std::max(0,count-1));
        if(count){int delta=vertical+std::exchange(pageDelta,0)*std::max(1,perPage);selection=((selection+delta)%count+count)%count;
            if(keys&(Confirm|Attack)){details=true;detailPage=0;}}
        else pageDelta=0;return true;
    }
};
inline std::string historyValue(const Json& record,const char* key){auto it=record.find(key);if(it==record.end()||it->is_null())return tr("Not recorded");if(it->is_string())return it->get<std::string>();if(it->is_primitive())return it->dump();return tr("Not recorded");}
inline std::string historyDetails(const Json& record){
    auto field=[&](const char* label,const char* key){return std::string(label)+": "+historyValue(record,key)+"\n";};
    std::string result=std::string(historyModeName(record.at("mode")))+" | "+record.at("mission").get<std::string>()+" | "+historyOutcomeName(record.at("outcome"))+"\n"+
        field(tr("Date (UTC)"),"utc")+field(tr("Duration (seconds)"),"seconds")+field(tr("Enemies defeated"),"kills")+field(tr("Data Posts activated"),"posts")+field(tr("Testing assists used"),"assisted");
    auto local=record.find("localActor");if(local!=record.end()&&local->is_number_integer()&&(*local==0||*local==1))result+=uiFormat("Local player: %d",local->get<int>()+1)+"\n";
    if(record.contains("teamScore")){result+=field(tr("Team score"),"teamScore");
        int rank=record.value("teamRank",0);constexpr const char* ranks[]{"-","C","B","A","S"};
        result+=std::string(tr("Team rank"))+": "+ranks[std::clamp(rank,0,4)]+"\n";}
    auto players=record.find("players");if(players!=record.end()&&players->is_array())for(size_t i=0;i<std::min(size_t(2),players->size());i++)if((*players)[i].is_object()){
        const auto& player=(*players)[i];result+="\n"+uiFormat("Player %d",static_cast<int>(i)+1)+"\n";
        if(player.contains("kills"))result+=std::string(tr("Enemies defeated"))+": "+historyValue(player,"kills")+"\n";
        if(player.contains("dataPosts"))result+=std::string(tr("Data Posts activated"))+": "+historyValue(player,"dataPosts")+"\n";
        for(const auto& pair:{std::pair{tr("Health"),"health"},{tr("T-ENG"),"teng"},{tr("Shots"),"shots"},{tr("Hits"),"hits"},{tr("Damage taken"),"damageTaken"},{tr("Points"),"points"},{tr("Deaths"),"deaths"}})result+=std::string(pair.first)+": "+historyValue(player,pair.second)+"\n";
    }
    result+="\n"+field(tr("Peer RTT (ms)"),"peerRttMs")+field(tr("Verification"),"verification")+field(tr("Event ID"),"event")+field(tr("Engine SHA-256"),"engine")+field(tr("Gameplay assets SHA-256"),"assets");
    return result;
}
}
