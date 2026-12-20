#include "online/server_query.hpp"
#include <cstdlib>
#include <iostream>
using namespace iv::online;
namespace {
int checks{};
void expect(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}++checks;}
}
int main() {
    auto e=endpoint("Example.ORG",9999);expect(e&&e->host=="example.org"&&e->port==9999,"normalizes DNS name");
    expect(address(*e)=="example.org:9999","format DNS address");
    auto ip=endpoint("[2001:db8::1]",443);expect(ip&&address(*ip)=="[2001:db8::1]:443","IPv6 formatting");
    expect(endpoint("127.0.0.1",9999).has_value(),"IPv4");
    for(auto invalid:{"","https://host","host/path","host?x","host:9999","a b","-bad","bad-","bad..example","user@host","host\r\n","host#x","[abc]"}){expect(!endpoint(invalid,9999),"reject invalid host");}
    expect(!endpoint("host",0)&&!endpoint("host",65536),"port validation");
    std::string error;
    constexpr auto sample=R"({"name":"Aurora \u2605","episode":2,"players":7,"maxplayers":32,"version":"2.2.1","resources":["one","two"],"addons":[],"downloadSize":18234455,"playerlist":["ignore me"],"extra":{"nested":[true,false,null,1.5,-2e3]}})";
    auto s=parseQuery(sample,error);expect(s&&error.empty(),"documented response");
    expect(s->episode==2&&s->players==7&&s->maxPlayers==32,"occupancy and episode");
    expect(s->name=="Aurora \xe2\x98\x85"&&s->version=="2.2.1","unicode and version");
    expect(s->downloadSize&&*s->downloadSize==18234455,"size");
    auto direct=parseQuery(R"({"name":"Server","version":"3","episode":0,"players":0,"maxplayers":100})",error);
    expect(direct&&!direct->downloadSize,"optional download size");
    for(auto bad:{
        R"({})",
        R"({"name":"x","name":"y","version":"3","episode":0,"players":0,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":101,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":-1,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":1.5,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":0,"maxplayers":0})",
        R"({"name":"x","version":"3","episode":0,"players":0,"maxplayers":100} garbage)",
        R"({"name":"x\n","version":"3","episode":0,"players":0,"maxplayers":100})",
        R"({"name":"x\uD800","version":"3","episode":0,"players":0,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":0,"maxplayers":100,"unknown":[})",
        R"({"name":"x","version":"3","episode":0,"players":4294967296,"maxplayers":100})",
        R"({"name":"x","version":"3","episode":0,"players":00,"maxplayers":100})"
    })expect(!parseQuery(bad,error)&&!error.empty(),"reject invalid/unsupported response");
    expect(!parseQuery(std::string(1024*1024+1,'x'),error),"response cap");
    std::string nested=R"({"name":"x","version":"3","episode":0,"players":0,"maxplayers":100,"x":)";
    nested+=std::string(27,'[')+"null"+std::string(27,']')+"}";
    expect(!parseQuery(nested,error),"nested response depth cap");
    std::cout<<checks<<" server query checks passed\n";
}
