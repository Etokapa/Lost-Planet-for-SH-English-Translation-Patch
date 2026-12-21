#pragma once
#include "campaign.hpp"
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace lp {
// Wrap returns the byte offset of the next line, measured with the active font.
// Never split a UTF-8 codepoint, drop a paragraph, or silently clip a long manual.
template<class Wrap> std::vector<std::string> readerPages(std::string_view source,int linesPerPage,Wrap wrap){
    std::vector<std::string> pages;std::string page;int lines=0;
    auto append=[&](std::string_view line){if(lines==std::max(1,linesPerPage)){pages.push_back(std::move(page));page.clear();lines=0;}
        if(lines++)page+='\n';page.append(line);};
    size_t begin=0;
    while(begin<source.size()){
        auto end=source.find('\n',begin);if(end==std::string_view::npos)end=source.size();
        auto line=source.substr(begin,end-begin);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        if(line.empty())append({});
        while(!line.empty()){
            size_t count=std::min(line.size(),static_cast<size_t>(wrap(line)));
            while(count&&count<line.size()&&(static_cast<unsigned char>(line[count])&0xc0)==0x80)--count;
            if(!count){count=1;while(count<line.size()&&(static_cast<unsigned char>(line[count])&0xc0)==0x80)++count;}
            append(line.substr(0,count));line.remove_prefix(count);
            while(!line.empty()&&(line.front()==' '||line.front()=='\t'))line.remove_prefix(1);
        }
        begin=end<source.size()?end+1:end;
    }
    if(lines||pages.empty())pages.push_back(std::move(page));return pages;
}
struct ReaderNavigation {
    int section{},page{};std::uint32_t pending{};
    void reset(){section=page=0;pending=0;}
    bool input(std::uint32_t keys,int sections,int pages){
        if(keys&Back)return false; // Independent of ImGui focus.
        int vertical=(keys&8?1:0)-(keys&4?1:0);
        if(vertical){section=(section+vertical+sections)%sections;page=0;return true;}
        int horizontal=(keys&(2|Confirm|Attack)?1:0)-(keys&1?1:0);
        page=std::clamp(page+horizontal,0,std::max(0,pages-1));return true;
    }
};
}
