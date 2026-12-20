#include "online/server_query.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <algorithm>
using namespace iv::online;
namespace {
int checks{};
void expect(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}++checks;}
const std::string first=R"({"id":"example.org:9999","address":"EXAMPLE.ORG","port":9999,"name":"Example Freeroam \u2605","episode":0,"players":7,"maxPlayers":32,"playerList":["ignored"],"version":"2.6.1","legacy":false,"resources":["ignored"],"addons":[],"downloadSize":513808575,"verified":true,"description":"Line one\nLine two \ud83c\udfae","languages":["en","fr"],"tags":["freeroam","deathmatch"],"links":{"discord":"https://example.org"},"official":true,"featured":false,"new":false,"trending":false,"nameStyle":null,"joinName":"demo"})";
const std::string second=R"({"address":"2001:db8::1","port":35000,"name":"Example TBoGT","episode":2,"players":0,"maxPlayers":96,"version":"2.4","description":"","languages":[],"tags":[],"links":null,"joinName":null,"downloadSize":null,"verified":false,"official":false})";
std::string envelope(std::string_view rows){return R"({"generatedAt":"2026-12-20T12:39:24.271Z","servers":[)"+std::string(rows)+"]}";}
std::string replace(std::string value,std::string_view from,std::string_view to){
    const auto at=value.find(from);if(at==std::string::npos)std::abort();value.replace(at,from.size(),to);return value;
}
ServerRow row(std::string_view host,bool fav,bool manual){
    ServerRow result{};result.endpoint=*endpoint(host,9999);result.favourite=fav;result.manual=manual;return result;
}
}
int main(int argc,char** argv){
    std::string err;
    auto result=parseDirectory(envelope(first+","+second),err);
    expect(result&&err.empty(),"observed master list shape");
    expect(result->generatedAt=="2026-12-20T12:39:24.271Z","timestamp");
    expect(result->servers.size()==2,"two parsed rows");
    auto& one=result->servers[0];
    expect(one.endpoint==*endpoint("example.org",9999),"directory address normalization");
    expect(one.info.name=="Example Freeroam \xe2\x98\x85","unicode server name");
    expect(one.info.episode==0&&one.info.players==7&&one.info.maxPlayers==32,"directory maxPlayers camel case");
    expect(one.info.version=="2.6.1"&&one.info.downloadSize==513808575,"version and resource size");
    expect(one.verified&&one.official&&one.joinName=="demo","metadata flags and join identifier");
    expect(one.languages==std::vector<std::string>{"en","fr"}&&one.tags==std::vector<std::string>{"freeroam","deathmatch"},"modes and languages");
    expect(one.description=="Line one\nLine two \xf0\x9f\x8e\xae","multiline description and emoji");
    expect(result->servers[1].joinName.empty()&&!result->servers[1].info.downloadSize,"nullable fields");
    expect(address(result->servers[1].endpoint)=="[2001:db8::1]:35000","IPv6 listing");
    expect(joinUrl(one.endpoint)=="https://api.happinessmp.net/v1/go/join/example.org%3A9999","official public join route");
    expect(joinUrl(result->servers[1].endpoint)=="https://api.happinessmp.net/v1/go/join/%5B2001%3Adb8%3A%3A1%5D%3A35000","IPv6 join encoding");
    expect(joinUrl({"bad/path",9999}).empty()&&joinUrl({"example.org",65536}).empty(),"invalid join endpoint");
    expect(appConnectUri(one.endpoint)=="hmp://connect/example.org:9999","app direct connection URI");
    expect(appConnectUri({"127.0.0.1",9999})=="hmp://connect/127.0.0.1:9999","local app connection URI");
    expect(appConnectUri({"EXAMPLE.ORG",35000})=="hmp://connect/example.org:35000","app direct connection normalization");
    expect(appConnectUri(result->servers[1].endpoint)=="hmp://connect/[2001:db8::1]:35000","IPv6 app connection URI");
    for(const auto& bad:std::vector<Endpoint>{{"bad/path",9999},{"bad?query",9999},{"bad#fragment",9999},{"bad%20host",9999},{"bad\"arg",9999},{"user@host",9999},{"bad host",9999},{"host",0},{"host",65536},{"host",4294967295u}})
        expect(appConnectUri(bad).empty(),"invalid app address rejected");
    auto empty=parseDirectory(envelope(""),err);expect(empty&&empty->servers.empty(),"empty directory is valid");
    for(const auto& bad:std::vector<std::string>{
        "{}",R"({"servers":[]})",R"({"generatedAt":"now","servers":null})",envelope(first)+ " garbage",
        R"({"generatedAt":"now","servers":[],"servers":[]})",R"({"generatedAt":"now","generatedAt":"later","servers":[]})",
        envelope(first+","+first),
        envelope(replace(first,"\"maxPlayers\":32","\"maxplayers\":32")),
        envelope(replace(first,"\"port\":9999","\"port\":0")),
        envelope(replace(first,"\"port\":9999","\"port\":65536")),
        envelope(replace(first,"\"players\":7","\"players\":33")),
        envelope(replace(first,"\"players\":7","\"players\":-1")),
        envelope(replace(first,"\"address\":\"EXAMPLE.ORG\"","\"address\":\"https://example.org\"")),
        envelope(replace(first,"\"verified\":true","\"verified\":\"yes\"")),
        envelope(replace(first,"\"verified\":true","\"verified\":true,\"verified\":false")),
        envelope(replace(first,"\"tags\":[\"freeroam\",\"deathmatch\"]","\"tags\":[1]")),
        envelope(replace(first,"\"joinName\":\"demo\"","\"joinName\":\"bad\\u0000slug\"")),
        envelope(replace(first,"\"name\":\"Example Freeroam \\u2605\"","\"name\":\"bad\\nname\""))
    })expect(!parseDirectory(bad,err)&&!err.empty(),"malformed or unsupported directory rejected");
    expect(!parseDirectory(std::string(directoryMaxBytes+1,' '),err),"response size cap");
    std::string many;
    for(std::size_t i=0;i<=directoryMaxRows;++i){
        if(i)many+=',';
        many+=replace(first,"EXAMPLE.ORG","host"+std::to_string(i)+".example.org");
    }
    expect(many.size()<directoryMaxBytes&&!parseDirectory(envelope(many),err),"row count cap");
    std::vector<ServerRow> rows{row("example.org",true,false),row("saved.example.org",true,false),row("manual.example.org",false,true),row("expired.example.org",false,false)};
    rows[0].info=ServerInfo{"Direct status","2.6",0,2,32,{}};rows[0].responseMs=50;
    rows[3].listing=DirectoryServer{};rows[3].listing->endpoint=rows[3].endpoint;
    mergeDirectory(rows,*result);
    expect(rows.size()==4,"merge replaces obsolete public row and adds new listing");
    expect(rows[0].listing&&rows[0].favourite&&rows[0].responseMs==50&&rows[0].info,"preserves overlapping favourite and direct-query state");
    expect(rows[0].displayInfo()->players==7,"directory displayed over old direct query");
    expect(rows[1].favourite&&!rows[1].listing&&rows[2].manual,"unlisted favourites and manual addresses preserved");
    expect(std::none_of(rows.begin(),rows.end(),[](const auto& r){return r.endpoint.host=="expired.example.org";}),"expired automatic row removed");
    mergeDirectory(rows,*empty);
    expect(rows.size()==3&&rows[0].displayInfo()->players==2&&!rows[0].listing,"empty successful list preserves manual and favourite rows plus direct info");
    using Clock=std::chrono::steady_clock;
    const auto now=Clock::time_point{}+std::chrono::seconds(100);
    expect(directoryRefreshDue({},now),"first open starts immediately");
    expect(!directoryRefreshDue(now,now+std::chrono::seconds(29)),"30 second rate limit");
    expect(directoryRefreshDue(now,now+std::chrono::seconds(30)),"refresh permitted at 30 seconds");
    expect(!directoryRefreshDue(now,now),"no overlapping interval");
    if(argc>1){
        std::ifstream file(argv[1],std::ios::binary);
        std::string raw((std::istreambuf_iterator<char>(file)),{});
        auto live=parseDirectory(raw,err);
        if(!live){std::cerr<<"Live response failed: "<<err<<'\n';return 1;}
        expect(live.has_value(),"actual public HTTPS response");
        std::cout<<"Live response parsed: "<<live->servers.size()<<" rows\n";
    }
    std::cout<<checks<<" master directory checks passed\n";
}
