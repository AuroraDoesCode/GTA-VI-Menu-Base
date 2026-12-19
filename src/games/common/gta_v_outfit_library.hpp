#pragma once
#include "games/gta_v_enhanced/features/player/outfits.hpp"
#include <filesystem>
#include <fstream>
namespace aurora::v_player {
using OutfitCatalog=enhanced::features::player::SavedOutfits;
inline bool load_outfits(const std::filesystem::path& path,OutfitCatalog& c){
    std::error_code ec;const bool exists=std::filesystem::exists(path,ec);if(ec)return false;if(!exists){c={};return true;}
    const auto size=std::filesystem::file_size(path,ec);if(ec||size>4*1024*1024)return false;
    std::ifstream in(path);return in&&c.load(in);
}
inline bool save_outfits(const std::filesystem::path& path,const OutfitCatalog& c){
    auto tmp=path;tmp+=".tmp";std::ofstream out(tmp,std::ios::trunc);if(!out)return false;
    const bool ok=c.save(out);out.close();std::error_code ec;if(!ok||!out){std::filesystem::remove(tmp,ec);return false;}
    std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return false;}return true;
}
}
