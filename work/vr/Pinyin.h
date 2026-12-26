#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// Input is untoned pinyin (use v for ü). All data stays on this PC.
class Pinyin {
    struct Entry { std::string key; std::wstring text; uint32_t score; };
    std::vector<Entry> dict;
    auto first(const std::string &key) const {
        return std::lower_bound(dict.begin(),dict.end(),key,
            [](const Entry& e,const std::string& k){ return e.key<k; });
    }
public:
    bool load(const std::filesystem::path& folder) {
        std::ifstream in(folder/L"pinyin.bin",std::ios::binary);
        char hdr[8];
        if(!in.read(hdr,8) || std::string(hdr,4)!="QP01") return false;
        auto little=[](const char* data){
            auto p=reinterpret_cast<const unsigned char*>(data);
            return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
        };
        uint32_t n=little(hdr+4);
        if(!n || n>300000) return false;
        std::vector<Entry> temp;
        temp.reserve(n);
        for(uint32_t i=0;i<n;++i) {
            if(!in.read(hdr,6) || hdr[0]<1 || hdr[0]>60 || hdr[1]<1 || hdr[1]>16) return false;
            char k[60], t[32];
            if(!in.read(k,hdr[0])||!in.read(t,2*hdr[1])) return false;
            Entry e{std::string(k,hdr[0]),{},little(hdr+2)};
            if(e.key.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=std::string::npos ||
                (!temp.empty() && e.key<temp.back().key)) return false;
            for(int j=0;j<hdr[1];++j) {
                wchar_t c=wchar_t(uint8_t(t[2*j])+(uint8_t(t[2*j+1])<<8));
                if(c<0x4e00||c>0x9fff) return false;
                e.text.push_back(c);
            }
            temp.push_back(std::move(e));
        }
        dict.swap(temp);
        return true;
    }
    std::vector<std::wstring> lookup(const std::wstring& spelling) const {
        std::vector<std::wstring> result;
        std::string key;
        bool split=false;
        for(auto c:spelling){
            if(c>=L'a'&&c<=L'z') key.push_back(char(c));
            else if(c>=L'A'&&c<=L'Z') key.push_back(char(c-L'A'+'a'));
            else if(c==L'\u00fc'||c==L'\u00dc') key.push_back('v');
            else if(c==L' '||c==L'\'') split=true;
            else if(!(c>=L'1'&&c<=L'5')) return {};
        }
        if(dict.empty()||key.empty()||key.size()>64) return {};
        auto it=first(key);
        while(it!=dict.end()&&it->key==key&&result.size()<36) {
            if(!split || it->text.size()>1) result.push_back(it->text);
            ++it;
        }
        std::wstring composed;
        if(result.empty()) {
            // Prefer full, frequent words when composing input that spans entries.
            struct Path { int cost=100000; std::wstring text; };
            std::vector<Path> best(key.size()+1);
            best[0].cost=0;
            for(size_t i=0;i<key.size();++i) if(best[i].cost<100000){
                for(size_t j=i+1;j<=key.size() && j<=i+40;++j){
                    auto piece=key.substr(i,j-i);
                    auto p=first(piece);
                    if(p==dict.end()||p->key.compare(0,piece.size(),piece)!=0) break;
                    if(p->key!=piece) continue;
                    int cost=best[i].cost+35;
                    for(auto f=p->score;f;f>>=1) --cost;
                    if(cost<best[j].cost) best[j]={cost,best[i].text+p->text};
                }
            }
            if(best.back().cost<100000) composed=best.back().text;
        }
        // Only keep the most useful completions for an unfinished spelling.
        if(result.size()<36) {
            std::vector<const Entry*> matches;
            for(;it!=dict.end() && it->key.compare(0,key.size(),key)==0;++it) matches.push_back(&*it);
            const size_t count=matches.size()<36?matches.size():36;
            std::partial_sort(matches.begin(),matches.begin()+count,matches.end(),
                [](auto a,auto b){
                    if(a->score!=b->score) return a->score>b->score;
                    if(a->key.size()!=b->key.size()) return a->key.size()<b->key.size();
                    return a->key<b->key;
                });
            if(!composed.empty()){
                if(count && matches.front()->score>=900000 && matches.front()->text.size()>=2)
                    result.push_back(matches.front()->text);
                if(result.empty()||result.front()!=composed) result.push_back(composed);
            }
            for(size_t i=0;i<count&&result.size()<36;++i)
                if(std::find(result.begin(),result.end(),matches[i]->text)==result.end()) result.push_back(matches[i]->text);
        }
        return result;
    }
};
