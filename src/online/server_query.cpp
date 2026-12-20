#include "online/server_query.hpp"
#include <charconv>
#include <algorithm>
#include <unordered_set>
#include <cctype>
#include <limits>
#include <stdexcept>

namespace iv::online {
std::optional<Endpoint> endpoint(std::string_view host,int port) {
    if(host.size()>=2&&host.front()=='['&&host.back()==']'){host=host.substr(1,host.size()-2);if(host.find(':')==std::string_view::npos)return {};}
    if(host.empty()||host.size()>253||port<1||port>65535)return {};
    bool ipv6=host.find(':')!=std::string_view::npos;
    for(unsigned char c:host) {
        const bool alnum=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
        if(ipv6) {if(!(std::isxdigit(c)||c==':'||c=='.'))return {};}
        else if(!(alnum||c=='.'||c=='-'))return {};
    }
    if(ipv6?host.find(':',host.find(':')+1)==std::string_view::npos:
       (host.front()=='.'||host.front()=='-'||host.back()=='.'||host.back()=='-'||host.find("..")!=std::string_view::npos))return {};
    std::string normalized(host);for(auto& c:normalized)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return Endpoint{std::move(normalized),static_cast<unsigned>(port)};
}
std::string address(const Endpoint& e) {
    return (e.host.find(':')!=std::string::npos?"["+e.host+"]":e.host)+":"+std::to_string(e.port);
}
namespace {
// Small bounded JSON reader. Unknown values are consumed without storing
// player names or resource lists. No key lookup by string scanning.
class Reader {
    std::string_view in;size_t pos{};
    [[noreturn]] void bad() const {throw std::runtime_error("Invalid server JSON");}
    void ws(){while(pos<in.size()&&(in[pos]==' '||in[pos]=='\t'||in[pos]=='\n'||in[pos]=='\r'))++pos;}
    unsigned hex4() {
        unsigned value=0;
        for(int n=0;n<4;++n) {
            if(pos>=in.size())bad();
            const char c=in[pos++];unsigned digit;
            if(c>='0'&&c<='9')digit=c-'0';else if(c>='a'&&c<='f')digit=c-'a'+10;
            else if(c>='A'&&c<='F')digit=c-'A'+10;else bad();
            value=(value<<4)|digit;
        }
        return value;
    }
    static void utf8(std::string& out,unsigned u) {
        if(u<=0x7f)out.push_back(static_cast<char>(u));
        else if(u<=0x7ff){out.push_back(static_cast<char>(0xc0|(u>>6)));out.push_back(static_cast<char>(0x80|(u&63)));}
        else if(u<=0xffff){out.push_back(static_cast<char>(0xe0|(u>>12)));out.push_back(static_cast<char>(0x80|((u>>6)&63)));out.push_back(static_cast<char>(0x80|(u&63)));}
        else {out.push_back(static_cast<char>(0xf0|(u>>18)));out.push_back(static_cast<char>(0x80|((u>>12)&63)));out.push_back(static_cast<char>(0x80|((u>>6)&63)));out.push_back(static_cast<char>(0x80|(u&63)));}
    }
    std::string_view number() {
        ws();size_t start=pos;
        if(pos<in.size()&&in[pos]=='-')++pos;
        const auto digits=[&](){size_t n=pos;while(pos<in.size()&&in[pos]>='0'&&in[pos]<='9')++pos;return pos>n;};
        if(pos<in.size()&&in[pos]=='0')++pos;else if(!digits())bad();
        if(pos<in.size()&&in[pos]=='.'){++pos;if(!digits())bad();}
        if(pos<in.size()&&(in[pos]=='e'||in[pos]=='E')){++pos;if(pos<in.size()&&(in[pos]=='+'||in[pos]=='-'))++pos;if(!digits())bad();}
        return in.substr(start,pos-start);
    }
public:
    explicit Reader(std::string_view source):in(source){}
    bool take(char c){ws();if(pos<in.size()&&in[pos]==c){++pos;return true;}return false;}
    void need(char c){if(!take(c))bad();}
    bool done(){ws();return pos==in.size();}
    std::string string() {
        need('"');std::string out;
        while(pos<in.size()){
            unsigned char c=static_cast<unsigned char>(in[pos++]);if(c=='"')return out;
            if(c<32)bad();
            if(c!='\\'){out.push_back(static_cast<char>(c));continue;}
            if(pos>=in.size())bad();
            switch(char e=in[pos++]) {
            case '"':case '\\':case '/':out+=e;break;
            case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;
            case 'r':out+='\r';break;case 't':out+='\t';break;
            case 'u': {
                unsigned u=hex4();
                if(u>=0xd800&&u<=0xdbff) {
                    if(pos+2>in.size()||in[pos++]!='\\'||in[pos++]!='u')bad();
                    unsigned v=hex4();if(v<0xdc00||v>0xdfff)bad();
                    u=0x10000+((u-0xd800)<<10)+(v-0xdc00);
                } else if(u>=0xdc00&&u<=0xdfff)bad();
                utf8(out,u);break;
            }
            default:bad();
            }
        }bad();
    }
    std::uint64_t integer() {
        auto s=number();std::uint64_t v{};
        auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
        if(ec!=std::errc{}||end!=s.data()+s.size())bad();
        return v;
    }
    bool literal(std::string_view value) {
        ws();if(in.substr(pos,value.size())!=value)return false;
        pos+=value.size();return true;
    }
    bool boolean() {
        if(literal("true"))return true;
        if(literal("false"))return false;
        bad();
    }
    void ignore(unsigned depth=0) {
        if(depth>24)bad();
        ws();if(pos>=in.size())bad();
        if(in[pos]=='"'){(void)string();return;}
        if(take('{')) {if(!take('}')){do{(void)string();need(':');ignore(depth+1);}while(take(','));need('}');}return;}
        if(take('[')) {if(!take(']')){do{ignore(depth+1);}while(take(','));need(']');}return;}
        for(auto x:{std::string_view("true"),std::string_view("false"),std::string_view("null")})if(in.substr(pos,x.size())==x){pos+=x.size();return;}
        (void)number();
    }
};
bool displayString(const std::string& s,size_t limit) {
    if(s.empty()||s.size()>limit)return false;
    for(unsigned char c:s)if(c<32||c==127)return false;
    return true;
}
}
std::optional<ServerInfo> parseQuery(std::string_view json,std::string& error) {
    error.clear();
    if(json.empty()||json.size()>1024*1024){error="Empty or oversized query response";return {};}
    try {
        Reader r(json);ServerInfo info;unsigned seen{};
        r.need('{');
        if(!r.take('}')) {
            do {
                auto key=r.string();r.need(':');unsigned bit=0;
                if(key=="name"){info.name=r.string();bit=1;}
                else if(key=="version"){info.version=r.string();bit=2;}
                else if(key=="episode"||key=="players"||key=="maxplayers") {
                    auto v=r.integer();if(v>std::numeric_limits<unsigned>::max())throw std::runtime_error("Out-of-range server metadata");
                    if(key=="episode"){info.episode=static_cast<unsigned>(v);bit=4;}
                    else if(key=="players"){info.players=static_cast<unsigned>(v);bit=8;}
                    else {info.maxPlayers=static_cast<unsigned>(v);bit=16;}
                } else if(key=="downloadSize"){info.downloadSize=r.integer();bit=32;}
                else r.ignore();
                if(bit&&seen&bit)throw std::runtime_error("Duplicate server metadata");
                seen|=bit;
            }while(r.take(','));
            r.need('}');
        }
        if(!r.done()||(seen&31)!=31||!displayString(info.name,512)||!displayString(info.version,128)||!info.maxPlayers||info.players>info.maxPlayers)
            throw std::runtime_error("Incomplete or unsupported server metadata");
        return info;
    }catch(const std::exception& e){error=e.what();return {};}
}

namespace {
unsigned uintField(Reader& r) {
    auto value=r.integer();
    if(value>std::numeric_limits<unsigned>::max())throw std::runtime_error("Directory number out of range");
    return static_cast<unsigned>(value);
}
std::string optionalText(Reader& r,std::size_t limit,bool multiline=false) {
    if(r.literal("null"))return {};
    auto text=r.string();
    if(text.size()>limit)throw std::runtime_error("Oversized directory text");
    for(unsigned char c:text)if((c<32&&!(multiline&&(c=='\r'||c=='\n'||c=='\t')))||c==127)
        throw std::runtime_error("Invalid control character in directory text");
    return text;
}
std::vector<std::string> textArray(Reader& r) {
    std::vector<std::string> items;
    r.need('[');
    if(!r.take(']')){
        do{
            auto value=r.string();
            if(items.size()>=64||!displayString(value,128))throw std::runtime_error("Invalid directory tags/languages");
            items.push_back(std::move(value));
        }while(r.take(','));
        r.need(']');
    }
    return items;
}
DirectoryServer readDirectoryServer(Reader& r) {
    DirectoryServer entry;
    std::string host;
    unsigned port{},seen{};
    r.need('{');
    if(!r.take('}')){
        do {
            auto key=r.string();r.need(':');unsigned bit{};
            if(key=="address"){host=r.string();bit=1;}
            else if(key=="port"){port=uintField(r);bit=2;}
            else if(key=="name"){entry.info.name=r.string();bit=4;}
            else if(key=="episode"){entry.info.episode=uintField(r);bit=8;}
            else if(key=="players"){entry.info.players=uintField(r);bit=16;}
            else if(key=="maxPlayers"){entry.info.maxPlayers=uintField(r);bit=32;}
            else if(key=="version"){entry.info.version=r.string();bit=64;}
            else if(key=="downloadSize"){if(!r.literal("null"))entry.info.downloadSize=r.integer();bit=128;}
            else if(key=="description"){entry.description=optionalText(r,8192,true);bit=256;}
            else if(key=="joinName"){entry.joinName=optionalText(r,100);bit=512;}
            else if(key=="tags"){entry.tags=textArray(r);bit=1024;}
            else if(key=="languages"){entry.languages=textArray(r);bit=2048;}
            else if(key=="verified"){entry.verified=r.boolean();bit=4096;}
            else if(key=="official"){entry.official=r.boolean();bit=8192;}
            else r.ignore(); // Never store playerList, resources or arbitrary external links.
            if(bit&&(seen&bit))throw std::runtime_error("Duplicate directory field");
            seen|=bit;
        }while(r.take(','));
        r.need('}');
    }
    const auto ep=port<=65535?endpoint(host,static_cast<int>(port)):std::nullopt;
    if((seen&127)!=127||!ep||!displayString(entry.info.name,512)||!displayString(entry.info.version,128)||
       !entry.info.maxPlayers||entry.info.players>entry.info.maxPlayers)
        throw std::runtime_error("Incomplete or unsupported listed server");
    entry.endpoint=*ep;
    return entry;
}
}
std::optional<DirectorySnapshot> parseDirectory(std::string_view json,std::string& error) {
    error.clear();
    if(json.empty()||json.size()>directoryMaxBytes){error="Empty or oversized directory response";return {};}
    try {
        Reader r(json);DirectorySnapshot result;bool seenServers=false,seenDate=false;
        std::unordered_set<std::string> keys;
        r.need('{');
        if(!r.take('}')){
            do {
                auto key=r.string();r.need(':');
                if(key=="generatedAt"){
                    if(seenDate)throw std::runtime_error("Duplicate directory timestamp");
                    seenDate=true;result.generatedAt=r.string();
                    if(!displayString(result.generatedAt,128))throw std::runtime_error("Invalid directory timestamp");
                }else if(key=="servers"){
                    if(seenServers)throw std::runtime_error("Duplicate directory server list");
                    seenServers=true;r.need('[');
                    if(!r.take(']')){
                        do{
                            if(result.servers.size()>=directoryMaxRows)throw std::runtime_error("Directory contains too many servers");
                            auto entry=readDirectoryServer(r);
                            if(!keys.insert(address(entry.endpoint)).second)throw std::runtime_error("Duplicate directory address");
                            result.servers.push_back(std::move(entry));
                        }while(r.take(','));
                        r.need(']');
                    }
                }else r.ignore();
            }while(r.take(','));
            r.need('}');
        }
        if(!r.done()||!seenServers||!seenDate)throw std::runtime_error("Incomplete or unsupported directory response");
        return result;
    }catch(const std::exception& ex){error=ex.what();return {};}
}
void mergeDirectory(std::vector<ServerRow>& rows,DirectorySnapshot snapshot) {
    for(auto& row:rows)row.listing.reset();
    for(auto& listing:snapshot.servers){
        auto it=std::find_if(rows.begin(),rows.end(),[&](const auto& row){return row.endpoint==listing.endpoint;});
        if(it==rows.end()){ServerRow row{};row.endpoint=listing.endpoint;row.listing=std::move(listing);rows.push_back(std::move(row));}
        else it->listing=std::move(listing);
    }
    std::erase_if(rows,[](const auto& row){return !row.listing&&!row.favourite&&!row.manual;});
}
bool directoryRefreshDue(std::chrono::steady_clock::time_point last,std::chrono::steady_clock::time_point now) {
    return last==std::chrono::steady_clock::time_point{}||now-last>=directoryInterval;
}
std::string joinUrl(const Endpoint& ep) {
    if(ep.port>65535)return {};
    const auto valid=endpoint(ep.host,static_cast<int>(ep.port));
    if(!valid)return {};
    std::string url="https://api.happinessmp.net/v1/go/join/";
    constexpr char hex[]="0123456789ABCDEF";
    for(unsigned char c:address(*valid)){
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'||c=='~')url+=static_cast<char>(c);
        else {url+='%';url+=hex[c>>4];url+=hex[c&15];}
    }
    return url;
}
std::string appConnectUri(const Endpoint& ep) {
    if(ep.port>65535)return {};
    const auto valid=endpoint(ep.host,static_cast<int>(ep.port));
    if(!valid)return {};
    // Only the validated, normalized host and numeric port reach the URI handler.
    return "hmp://connect/"+address(*valid);
}

}
