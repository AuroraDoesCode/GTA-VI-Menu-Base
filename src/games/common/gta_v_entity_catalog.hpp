#pragma once
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <set>
#include <array>
namespace aurora::v_vehicle {

inline constexpr std::string_view ped_models[]={"a_m_m_business_01","a_m_y_business_01","a_f_y_business_01","a_f_m_business_02","a_m_y_hipster_01","a_f_y_hipster_01","a_m_y_hipster_02","a_f_y_hipster_02","a_m_m_bevhills_01","a_f_m_bevhills_01","a_m_y_beach_01","a_f_y_beach_01","a_m_y_runner_01","a_f_y_runner_01","a_m_m_farmer_01","a_m_m_hillbilly_01","a_m_y_skater_01","a_f_y_tourist_01","s_m_y_cop_01","s_f_y_cop_01","s_m_y_sheriff_01","s_f_y_sheriff_01","s_m_m_paramedic_01","s_m_y_fireman_01","s_m_y_construct_01","s_m_y_garbage","s_m_m_security_01","s_m_m_doctor_01","s_m_m_pilot_01","s_m_y_pilot_01","s_m_y_chef_01","s_m_y_waiter_01","s_m_y_dealer_01","u_m_m_jesus_01","ig_lestercrest","ig_lamardavis","ig_amandatownley","ig_tracydisanto","ig_jimmydisanto","ig_taocheng","ig_ron","ig_wade","ig_davenorton","ig_fabien","ig_molly","ig_devin","ig_omega","ig_tanisha","ig_chengsr","ig_stretch","ig_ortega"};
inline constexpr std::string_view animal_models[]={"a_c_boar","a_c_cat_01","a_c_chickenhawk","a_c_chimp","a_c_chop","a_c_cormorant","a_c_cow","a_c_coyote","a_c_crow","a_c_deer","a_c_hen","a_c_husky","a_c_mtlion","a_c_pig","a_c_pigeon","a_c_poodle","a_c_pug","a_c_rabbit_01","a_c_rat","a_c_retriever","a_c_rhesus","a_c_rottweiler","a_c_seagull","a_c_shepherd","a_c_westy"};
inline constexpr std::string_view object_models[]={"prop_barrier_work05","prop_barrier_work06a","prop_barrier_work01a","prop_roadcone02a","prop_roadcone01a","prop_mp_cone_01","prop_mp_barrier_02b","prop_beachball_02","prop_beach_parasol_01","prop_beach_lilo_01","prop_bench_01a","prop_bench_02","prop_bin_01a","prop_bin_05a","prop_dumpster_01a","prop_dumpster_02a","prop_box_wood01a","prop_box_wood02a","prop_boxpile_06b","prop_cardbordbox_01a","prop_pallet_01a","prop_pallet_02a","prop_barrel_01a","prop_barrel_02a","prop_rub_tyre_01","prop_rub_tyre_02","prop_ld_crate_01","prop_cs_cardbox_01","prop_chair_01a","prop_chair_02","prop_table_03","prop_table_02","prop_couch_01","prop_couch_04","prop_tv_flat_01","prop_laptop_01a","prop_monitor_01c","prop_office_chair_01","prop_keyboard_01a","prop_tool_box_04","prop_tool_bench01","prop_toolchest_01","prop_worklight_03a","prop_fncwood_01a","prop_fncwood_02b","prop_fncsec_01a","prop_container_01a","prop_container_03a","prop_air_bigradar","prop_air_lights_02a","prop_air_stair_01","prop_traffic_01a","prop_traffic_03a","prop_streetlight_01","prop_streetlight_03","prop_fire_hydrant_1","prop_postbox_01a","prop_news_disp_01a","prop_vend_soda_01","prop_vend_soda_02","prop_atm_01","prop_atm_02","prop_phonebox_01a","prop_skate_flatramp","prop_skate_quartpipe","prop_skate_halfpipe","prop_skate_kickers","prop_yoga_mat_01","prop_golf_bag_01","prop_poolball_1","prop_bskball_01","prop_tennis_ball","prop_plant_int_01a","prop_plant_int_02a","prop_rock_4_big2","prop_rock_4_c","prop_tree_pine_01","prop_tree_birch_01","prop_ld_ferris_wheel","prop_ld_farm_couch01","prop_cs_burger_01","prop_cs_beer_bot_01"};
inline std::string fold_model(std::string_view s){std::string r(s);for(auto& c:r)if(c>='A'&&c<='Z')c+=32;return r;}
inline bool valid_model_name(std::string_view s){return !s.empty()&&s.size()<=63&&std::all_of(s.begin(),s.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';});}
struct EntityCatalog {
    std::vector<std::string> peds,animals,objects;
    EntityCatalog(){for(auto s:ped_models)peds.emplace_back(s);for(auto s:animal_models)animals.emplace_back(s);for(auto s:object_models)objects.emplace_back(s);normalize(peds);normalize(animals);normalize(objects);}
    static void normalize(std::vector<std::string>& v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());}

    bool load(const std::filesystem::path& path,bool object){
        std::error_code ec;if(!std::filesystem::exists(path,ec))return !ec;
        auto bytes=std::filesystem::file_size(path,ec);if(ec||bytes>8*1024*1024)return false;
        std::ifstream in(path);if(!in)return false;
        auto next=*this;std::string s;std::size_t lines=0;
        while(std::getline(in,s)){
            if(++lines>100000||s.size()>512)return false;
            auto first=s.find_first_not_of(" \t\r");if(first==std::string::npos||s[first]=='#'||s[first]==';')continue;
            auto last=s.find_last_not_of(" \t\r");auto name=fold_model(std::string_view(s).substr(first,last-first+1));
            if(!valid_model_name(name))continue;
            (object?next.objects:(name.starts_with("a_c_")?next.animals:next.peds)).push_back(std::move(name));
        }
        if(in.bad())return false;
        normalize(next.peds);normalize(next.animals);normalize(next.objects);*this=std::move(next);return true;
    }
};
}
