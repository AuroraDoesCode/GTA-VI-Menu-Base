#pragma once
#include "dx12.hpp"
#include "scripts.hpp"
#include <utility>
namespace aurora {
class Dashboard {
    Dx12& graphics_;
    std::filesystem::path assets_;
    Scripts* scripts_;
    ImTextureID atlas_{};
    int page_=0;
    bool visible_=true, purple_=true, in_game_=false;
    std::filesystem::path selected_;
    std::string asset_error_;
    std::chrono::steady_clock::time_point start_=std::chrono::steady_clock::now();
public:
    Dashboard(Dx12&,Scripts*,std::filesystem::path assets, bool in_game=false);
    Dashboard(Dx12& g,Scripts& scripts,std::filesystem::path assets,bool in_game=false):Dashboard(g,&scripts,std::move(assets),in_game){}
    void draw();
    bool visible() const {return visible_;}
};
}
