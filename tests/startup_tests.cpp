#include "core/startup_config.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace aurora::startup_config;
void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto title:{L"Americas | Darner v2026.12.04.01",L"Americas | VIctory",L"Americas |",L"aMeRiCaS | Other",L"Prefix: Americas | custom host"})check(matches_game_title(title));
    for(auto title:{L"",L"Americas",L"Americas| Darner",L"Darner",L"America |",L"Americas - Darner",L"Americas /"})check(!matches_game_title(title));
    auto dir=std::filesystem::temp_directory_path()/("aurora-startup-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    auto renderer=dir/"dll_mode.txt",game=dir/"game_mode.txt";
    auto expect=[&](const auto& file,bool render,std::string_view value,Source source){auto got=read(file,render);check(got.value==value&&got.source==source);};
    auto write=[](const auto& file,const char* value){std::ofstream f(file,std::ios::binary);f<<value;check(bool(f));};
    expect(renderer,true,"composition",Source::Default);expect(game,false,"native-vehicle",Source::Default);
    for(auto value:{"observe","present","capture","attach","label","menu","overlay","composition"}){write(renderer,value);expect(renderer,true,value,Source::Override);}
    for(auto value:{"off","discover","native-readonly","native-player","native-vehicle"}){write(game,value);expect(game,false,value,Source::Override);}
    write(game,"\xEF\xBB\xBF" "native-vehicle\r\n");expect(game,false,"native-vehicle",Source::Override);
    write(renderer," composition \r\n");expect(renderer,true,"composition",Source::Override);
    for(auto value:{"","invalid","off native-vehicle","\xEF\xBB\xBF"}){write(game,value);expect(game,false,"off",Source::Invalid);}
    for(auto value:{"","invalid","composition menu"}){write(renderer,value);expect(renderer,true,"observe",Source::Invalid);}
    std::filesystem::remove(game);std::filesystem::remove(renderer);std::filesystem::create_directory(game);expect(game,false,"off",Source::Invalid);
    std::filesystem::remove_all(dir);
    std::cout<<"Startup config tests passed\n";
}
