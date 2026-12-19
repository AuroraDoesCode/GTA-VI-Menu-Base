#pragma once
#include "games/rdr2/gameplay_adapter.hpp"
#include "games/rdr2/typed_natives/natives.hpp"
#include <cmath>
#include <algorithm>
#include <thread>

namespace aurora::rdr2 {


using SessionProbe = Session (*)() noexcept;
class NativeGameplayAdapter final : public GameplayAdapter {
    using I = typed::NativeIndex;
    using Inv = typed::NativeInvoker;
    using Table = typed::NativeTable;
    SessionProbe probe_;
    const std::thread::id owner_ = std::this_thread::get_id();
    template<I Index, class Ret, class... A>
    static native::Result<Ret> call(A... args) noexcept {
        return Inv::call<static_cast<int>(Index), Ret, false>(args...);
    }
    template<I... Index> static bool have() noexcept {
        return Table::bound() && !Inv::faulted() && (Table::usable(static_cast<std::size_t>(Index)) && ...);
    }
    bool owner() const noexcept { return owner_ == std::this_thread::get_id(); }
    Session session() const noexcept {
        if (!owner() || !probe_ || !Table::bound() || Inv::faulted()) return Session::Unknown;
        return GameChecks::rdr2_native_session<I>(probe_(), []<I index>() noexcept {
            return call<index,int>();
        });
    }
    static std::optional<Vitals> vitals(int ped,bool read_cores=false) noexcept {
        const auto e = call<I::DOES_ENTITY_EXIST,int>(ped);
        if (!e || !e.value || ped <= 0) return {};
        const auto h = call<I::GET_ENTITY_HEALTH,int>(ped);
        const auto m = call<I::GET_ENTITY_MAX_HEALTH,int>(ped,0);
        if (!h || !m || h.value < 0 || m.value <= 0 || h.value > m.value) return {};
        Vitals v{h.value,m.value};

        if(read_cores&&have<I::_GET_ATTRIBUTE_CORE_VALUE>()) for(int i=0;i<3;++i){
            const auto c=call<I::_GET_ATTRIBUTE_CORE_VALUE,int>(ped,i);
            if(c&&c.value>=0&&c.value<=100)v.cores[i]=c.value;
        }
        if(read_cores&&have<I::GET_ATTRIBUTE_RANK>())for(int i=0;i<3;++i){const auto rank=call<I::GET_ATTRIBUTE_RANK,int>(ped,i);if(rank&&rank.value>=0&&rank.value<=100)v.ranks[i]=rank.value;}
        if(read_cores&&have<I::GET_ATTRIBUTE_BASE_RANK,I::GET_MAX_ATTRIBUTE_RANK>())for(int i=0;i<3;++i){
            const auto rank=call<I::GET_ATTRIBUTE_BASE_RANK,int>(ped,i),max=call<I::GET_MAX_ATTRIBUTE_RANK,int>(ped,i);
            if(rank&&max&&rank.value>=0&&max.value>0&&max.value<=100&&rank.value<=max.value){v.base_ranks[i]=rank.value;v.max_ranks[i]=max.value;}
        }
        if(have<I::_GET_PED_STAMINA_NORMALIZED>()){
            const auto stamina=call<I::_GET_PED_STAMINA_NORMALIZED,float>(ped);
            if(stamina&&std::isfinite(stamina.value)&&stamina.value>=0&&stamina.value<=1.f)v.stamina=stamina.value*100.f;
        }

        return v;
    }
    static std::optional<WorldClock> clock() noexcept {
        const auto h = call<I::GET_CLOCK_HOURS,int>();
        const auto m = call<I::GET_CLOCK_MINUTES,int>();
        if (!h || !m || h.value < 0 || h.value >= 24 || m.value < 0 || m.value >= 60) return {};
        return WorldClock{h.value,m.value};
    }
    static std::optional<int> player_index(int ped) noexcept {
        if (!have<I::PLAYER_ID,I::GET_PLAYER_PED>()) return {};
        const auto id = call<I::PLAYER_ID,int>();
        if (!id || id.value < 0) return {};
        const auto check = call<I::GET_PLAYER_PED,int>(id.value);
        if (!check || check.value != ped) return {};
        return id.value;
    }
    static void weapon_sample(int ped, PlayerState& p) noexcept {
        if(!have<I::GET_CURRENT_PED_WEAPON,I::IS_WEAPON_VALID,I::GET_AMMO_IN_PED_WEAPON,I::GET_MAX_AMMO>())return;
        std::uint32_t weapon=0; int max=-1;
        const auto current=call<I::GET_CURRENT_PED_WEAPON,int>(ped,&weapon,0,0,0);
        if(!current||!current.value||!weapon||weapon==0xA2719263u)return;
        const auto valid=call<I::IS_WEAPON_VALID,int>(weapon);
        if(!valid||!valid.value)return;
        const auto ammo=call<I::GET_AMMO_IN_PED_WEAPON,int>(ped,weapon);
        const auto capacity=call<I::GET_MAX_AMMO,int>(ped,&max,weapon);
        if(!ammo||ammo.value<0||!capacity||!capacity.value||max<0||max>100000||ammo.value>max)return;
        p.weapon=weapon;p.ammo=ammo.value;p.max_ammo=max;
    }
    Sample read() const noexcept {
        Sample s{}; s.session = session();
        const auto p = call<I::PLAYER_PED_ID,int>();
        if (!p || p.value <= 0) return s;
        const auto v = vitals(p.value,true);
        const auto xyz = call<I::GET_ENTITY_COORDS,typed::ScrVector>(p.value,0,1);
        const auto heading = call<I::GET_ENTITY_HEADING,float>(p.value);
        if (!v || !xyz || !heading || !std::isfinite(xyz.value.x) || !std::isfinite(xyz.value.y) || !std::isfinite(xyz.value.z) || !std::isfinite(heading.value)) return s;
        PlayerState player{static_cast<std::uint64_t>(p.value),*v,xyz.value.x,xyz.value.y,xyz.value.z,heading.value};
        if (const auto on = call<I::IS_PED_ON_MOUNT,int>(p.value); on && on.value) {
            if (const auto mount = call<I::GET_MOUNT,int>(p.value); mount && mount.value > 0) {
                if (auto mv = vitals(mount.value)) {
                    if(have<I::_GET_ATTRIBUTE_CORE_VALUE>())for(int i=0;i<2;++i){const auto c=call<I::_GET_ATTRIBUTE_CORE_VALUE,int>(mount.value,i);if(c&&c.value>=0&&c.value<=100)mv->cores[i]=c.value;}
                    player.mount = MountState{static_cast<std::uint64_t>(mount.value),*mv};
                }
            }
        }
        if(have<I::IS_PED_ON_FOOT,I::IS_PED_ON_MOUNT,I::IS_PED_IN_ANY_VEHICLE>()){
            const auto foot=call<I::IS_PED_ON_FOOT,int>(p.value),mount=call<I::IS_PED_ON_MOUNT,int>(p.value),vehicle=call<I::IS_PED_IN_ANY_VEHICLE,int>(p.value,1);
            player.on_foot=foot&&foot.value==1&&mount&&mount.value==0&&vehicle&&vehicle.value==0;
        }
        weapon_sample(p.value,player);
        if(have<I::GET_NUM_META_PED_OUTFITS,I::_GET_PED_META_OUTFIT_HASH>()){
            const auto count=call<I::GET_NUM_META_PED_OUTFITS,int>(p.value);
            const auto hash=call<I::_GET_PED_META_OUTFIT_HASH,std::uint32_t>(p.value);
            if(count&&count.value>=0&&count.value<=4096&&hash){player.outfit_count=count.value;player.outfit_hash=hash.value;}
        }
        if (have<I::IS_ENTITY_VISIBLE>()) if (const auto v = call<I::IS_ENTITY_VISIBLE,int>(p.value); v) player.visible = v.value != 0;
        if (have<I::CAN_PED_RAGDOLL>()) if (const auto v = call<I::CAN_PED_RAGDOLL,int>(p.value); v) player.ragdoll = v.value != 0;
        if (have<I::GET_PLAYER_INVINCIBLE>()) if (const auto id = player_index(p.value))
            if (const auto v = call<I::GET_PLAYER_INVINCIBLE,int>(*id); v) player.invincible = v.value != 0;
        if (have<I::GET_ENTITY_MODEL>()) if (const auto v = call<I::GET_ENTITY_MODEL,std::uint32_t>(p.value); v) player.model = v.value;
        if (have<I::GET_FRAME_COUNT>()) if (const auto v = call<I::GET_FRAME_COUNT,int>(); v) s.frame = v.value;
        if (have<I::GET_GAME_TIMER>()) if (const auto v = call<I::GET_GAME_TIMER,int>(); v) s.timer_ms = v.value;
        if(have<I::_MONEY_GET_CASH_BALANCE>())if(const auto cash=call<I::_MONEY_GET_CASH_BALANCE,int>();cash&&cash.value>=0)s.cash_cents=cash.value;
        s.clock = clock();
        if (Inv::faulted()) return {};
        s.player = player;
        return s;
    }
public:
    explicit NativeGameplayAdapter(SessionProbe probe) noexcept : probe_(probe) {}
    NativeCounts native_counts() const noexcept override {
        return owner() && Table::bound() ? NativeCounts{Table::size(), Table::usable_count()} : NativeCounts{};
    }
    Capabilities capabilities() const noexcept override {
        Capabilities c{};
        if (!owner()) return c;
        c.restore_health = have<I::SET_ENTITY_HEALTH,I::GET_ENTITY_HEALTH,I::GET_ENTITY_MAX_HEALTH>();
        c.restore_mount_health = c.restore_health && have<I::IS_PED_ON_MOUNT,I::GET_MOUNT>();
        c.restore_stamina=have<I::_GET_PED_STAMINA_NORMALIZED,I::PLAYER_ID,I::GET_PLAYER_PED,I::RESTORE_PLAYER_STAMINA>();
        c.restore_mount_stamina=have<I::IS_PED_ON_MOUNT,I::GET_MOUNT,I::_GET_PED_STAMINA_NORMALIZED,I::_GET_PED_MAX_STAMINA,I::_RESTORE_PED_STAMINA>();
        c.set_clock = have<I::SET_CLOCK_TIME,I::GET_CLOCK_HOURS,I::GET_CLOCK_MINUTES>();
        c.god = have<I::PLAYER_ID,I::GET_PLAYER_PED,I::SET_PLAYER_INVINCIBLE,I::GET_PLAYER_INVINCIBLE>();
        c.health_percent = c.restore_health;
        c.heading = have<I::SET_ENTITY_HEADING,I::GET_ENTITY_HEADING>();
        c.visibility = have<I::SET_ENTITY_VISIBLE,I::IS_ENTITY_VISIBLE>();
        c.ragdoll = have<I::SET_PED_CAN_RAGDOLL,I::CAN_PED_RAGDOLL>();
        c.clean = have<I::CLEAR_PED_BLOOD_DAMAGE>();
        c.pause_clock = have<I::PAUSE_CLOCK>();
        c.time_scale = have<I::SET_TIME_SCALE>();
        c.cores = have<I::_GET_ATTRIBUTE_CORE_VALUE,I::_SET_ATTRIBUTE_CORE_VALUE>();
        c.cash_write=have<I::_MONEY_GET_CASH_BALANCE,I::_MONEY_INCREMENT_CASH_BALANCE,I::_MONEY_DECREMENT_CASH_BALANCE>();
        c.rank_write=have<I::GET_ATTRIBUTE_BASE_RANK,I::GET_MAX_ATTRIBUTE_RANK,I::SET_ATTRIBUTE_BASE_RANK>();
        c.teleport=have<I::IS_PED_ON_FOOT,I::IS_PED_ON_MOUNT,I::IS_PED_IN_ANY_VEHICLE,I::SET_ENTITY_COORDS_NO_OFFSET,I::GET_ENTITY_COORDS>();
        c.ammo_write=have<I::GET_CURRENT_PED_WEAPON,I::IS_WEAPON_VALID,I::GET_AMMO_IN_PED_WEAPON,I::GET_MAX_AMMO,I::SET_PED_AMMO>();
        c.mount_cores=c.cores&&have<I::IS_PED_ON_MOUNT,I::GET_MOUNT>();
        c.outfit_presets=have<I::GET_NUM_META_PED_OUTFITS,I::_GET_PED_META_OUTFIT_HASH,I::_EQUIP_META_PED_OUTFIT_PRESET,I::GET_ENTITY_MODEL,I::IS_PED_ON_FOOT,I::IS_PED_ON_MOUNT,I::IS_PED_IN_ANY_VEHICLE>();
        c.character_scale=have<I::_SET_PED_SCALE,I::GET_ENTITY_MODEL,I::IS_PED_ON_FOOT,I::IS_PED_ON_MOUNT,I::IS_PED_IN_ANY_VEHICLE>();
        return c;
    }
    Sample sample() noexcept override {
        if (!owner()) return {};
        Inv::Scope scope;
        return scope.active() ? read() : Sample{};
    }
    Result execute(Request r,std::uint64_t player_id,std::uint64_t mount_id) noexcept override {
        if (!owner()) return Result::Failed;
        Inv::Scope scope;
        if (!scope.active()) return Result::Failed;
        const auto before = read();
        if (!before.player || before.player->id != player_id) return Result::Cancelled;
        const auto caps = capabilities();
        if (r.operation == Operation::SetClock) {
            if (!caps.set_clock || !before.clock || r.clock.hour < 0 || r.clock.hour >= 24 || r.clock.minute < 0 || r.clock.minute >= 60) return Result::Rejected;
            if (!call<I::SET_CLOCK_TIME,void>(r.clock.hour,r.clock.minute,0)) return Result::Failed;
            const auto after = clock();
            return after && after->hour == r.clock.hour && after->minute == r.clock.minute ? Result::Confirmed : Result::Returned;
        }
        const int player = static_cast<int>(player_id);
        switch (r.operation) {
        case Operation::OutfitPreset:{
            const auto& p=*before.player;
            if(!caps.outfit_presets||!p.on_foot||p.vitals.health<=0||!r.model||p.model!=r.model||r.amount<0||r.amount>=p.outfit_count)return Result::Rejected;


            return call<I::_EQUIP_META_PED_OUTFIT_PRESET,void>(player,r.amount,0)?Result::Returned:Result::Failed;
        }
        case Operation::CharacterScale:{
            const auto& p=*before.player;
            if(!caps.character_scale||!p.on_foot||p.vitals.health<=0||!r.model||p.model!=r.model||!std::isfinite(r.value)||r.value<.75f||r.value>1.25f)return Result::Rejected;
            return call<I::_SET_PED_SCALE,void>(player,r.value)?Result::Returned:Result::Failed;
        }
        case Operation::Teleport:{
            if(!caps.teleport||!before.player->on_foot||!valid_position(r.position))return Result::Rejected;
            if(!call<I::SET_ENTITY_COORDS_NO_OFFSET,void>(player,r.position[0],r.position[1],r.position[2],0,0,1))return Result::Failed;
            const auto pos=call<I::GET_ENTITY_COORDS,typed::ScrVector>(player,0,1);
            return pos&&std::abs(pos.value.x-r.position[0])<1.f&&std::abs(pos.value.y-r.position[1])<1.f&&std::abs(pos.value.z-r.position[2])<1.f?Result::Confirmed:Result::Returned;
        }
        case Operation::SetCurrentAmmo:{
            if(!caps.ammo_write||!r.weapon||before.player->weapon!=r.weapon||r.amount<0||r.amount>before.player->max_ammo)return Result::Rejected;
            if(!call<I::SET_PED_AMMO,void>(player,r.weapon,r.amount))return Result::Failed;
            PlayerState after{};weapon_sample(player,after);
            return after.weapon==r.weapon&&after.ammo==r.amount?Result::Confirmed:Result::Returned;
        }
        case Operation::RestoreMountHealthCore: case Operation::RestoreMountStaminaCore:{
            if(!caps.mount_cores||!before.player->mount||before.player->mount->id!=mount_id)return Result::Cancelled;
            const int i=r.operation==Operation::RestoreMountHealthCore?0:1;
            if(before.player->mount->vitals.cores[i]<0)return Result::Rejected;
            if(!call<I::_SET_ATTRIBUTE_CORE_VALUE,void>(int(mount_id),i,100))return Result::Failed;
            const auto after=call<I::_GET_ATTRIBUTE_CORE_VALUE,int>(int(mount_id),i);
            return after&&after.value==100?Result::Confirmed:Result::Returned;
        }
        case Operation::SetStoryCash:{
            if(!caps.cash_write||!before.cash_cents||r.amount<0||r.amount>2000000000)return Result::Rejected;
            const auto old=*before.cash_cents;
            if(old==r.amount)return Result::Confirmed;
            const auto ok=r.amount>old?call<I::_MONEY_INCREMENT_CASH_BALANCE,int>(r.amount-old,std::uint32_t{0x2CD419DC}):call<I::_MONEY_DECREMENT_CASH_BALANCE,int>(old-r.amount);
            if(!ok||!ok.value)return Result::Failed;
            const auto after=call<I::_MONEY_GET_CASH_BALANCE,int>();return after&&after.value==r.amount?Result::Confirmed:Result::Returned;
        }
        case Operation::SetAttributeRank:{
            if(!caps.rank_write||r.slot<0||r.slot>2||r.amount<1||before.player->vitals.max_ranks[r.slot]<r.amount||before.player->vitals.base_ranks[r.slot]<0)return Result::Rejected;
            if(!call<I::SET_ATTRIBUTE_BASE_RANK,void>(player,r.slot,r.amount))return Result::Failed;
            const auto after=call<I::GET_ATTRIBUTE_BASE_RANK,int>(player,r.slot);return after&&after.value==r.amount?Result::Confirmed:Result::Returned;
        }
        case Operation::RestoreStamina: {
            if(!caps.restore_stamina||!before.player->vitals.stamina)return Result::Rejected;
            const auto id=player_index(player);if(!id)return Result::Cancelled;
            if(!call<I::RESTORE_PLAYER_STAMINA,void>(*id,1.f))return Result::Failed;
            const auto after=call<I::_GET_PED_STAMINA_NORMALIZED,float>(player);
            return after&&std::isfinite(after.value)&&after.value>=.99f&&after.value<=1.f?Result::Confirmed:Result::Returned;
        }
        case Operation::RestoreMountStamina: {
            if(!caps.restore_mount_stamina||!before.player->mount||before.player->mount->id!=mount_id)return Result::Cancelled;
            if(!before.player->mount->vitals.stamina)return Result::Rejected;
            const auto mount=static_cast<int>(mount_id);const auto max=call<I::_GET_PED_MAX_STAMINA,float>(mount);
            if(!max||!std::isfinite(max.value)||max.value<=0||max.value>100000.f)return Result::Rejected;
            if(!call<I::_RESTORE_PED_STAMINA,void>(mount,max.value))return Result::Failed;
            const auto after=call<I::_GET_PED_STAMINA_NORMALIZED,float>(mount);
            return after&&std::isfinite(after.value)&&after.value>=.99f&&after.value<=1.f?Result::Confirmed:Result::Returned;
        }
        case Operation::RestoreHealthCore: case Operation::RestoreStaminaCore: case Operation::RestoreDeadEyeCore: {
            const int i=r.operation==Operation::RestoreHealthCore?0:r.operation==Operation::RestoreStaminaCore?1:2;
            if(!caps.cores||before.player->vitals.cores[i]<0)return Result::Rejected;
            if(!call<I::_SET_ATTRIBUTE_CORE_VALUE,void>(player,i,100))return Result::Failed;
            const auto c=call<I::_GET_ATTRIBUTE_CORE_VALUE,int>(player,i);
            return c&&c.value==100?Result::Confirmed:Result::Returned;
        }
        case Operation::God: {
            if (!caps.god || !before.player->invincible.has_value()) return Result::Rejected;
            const auto id = player_index(player);
            if (!id) return Result::Cancelled;
            if (!call<I::SET_PLAYER_INVINCIBLE,void>(*id,int(r.on))) return Result::Failed;
            const auto v = call<I::GET_PLAYER_INVINCIBLE,int>(*id);
            return v && (v.value != 0) == r.on ? Result::Confirmed : Result::Returned;
        }
        case Operation::Heading: {
            if (!caps.heading || !std::isfinite(r.value) || r.value < 0 || r.value > 360) return Result::Rejected;
            if (!call<I::SET_ENTITY_HEADING,void>(player,r.value)) return Result::Failed;
            const auto v = call<I::GET_ENTITY_HEADING,float>(player);
            return v && std::isfinite(v.value) && std::abs(std::remainder(v.value-r.value,360.f)) < 1.f ? Result::Confirmed : Result::Returned;
        }
        case Operation::Visibility: {
            if (!caps.visibility || !before.player->visible) return Result::Rejected;
            if (!call<I::SET_ENTITY_VISIBLE,void>(player,int(r.on))) return Result::Failed;
            const auto v = call<I::IS_ENTITY_VISIBLE,int>(player);
            return v && (v.value != 0) == r.on ? Result::Confirmed : Result::Returned;
        }
        case Operation::Ragdoll: {
            if (!caps.ragdoll || !before.player->ragdoll) return Result::Rejected;
            if (!call<I::SET_PED_CAN_RAGDOLL,void>(player,int(r.on))) return Result::Failed;
            const auto v = call<I::CAN_PED_RAGDOLL,int>(player);
            return v && (v.value != 0) == r.on ? Result::Confirmed : Result::Returned;
        }
        case Operation::Clean:
            return !caps.clean ? Result::Rejected : call<I::CLEAR_PED_BLOOD_DAMAGE,void>(player) ? Result::Returned : Result::Failed;
        case Operation::PauseClock:
            return !caps.pause_clock ? Result::Rejected : call<I::PAUSE_CLOCK,void>(int(r.on),0) ? Result::Returned : Result::Failed;
        case Operation::TimeScale:
            if (!caps.time_scale || !std::isfinite(r.value) || r.value < .1f || r.value > 1.f) return Result::Rejected;
            return call<I::SET_TIME_SCALE,void>(r.value) ? Result::Returned : Result::Failed;
        default: break;
        }
        if (r.operation != Operation::RestoreHealth && r.operation != Operation::RestoreMountHealth && r.operation != Operation::HealthPercent) return Result::Rejected;
        int ped = static_cast<int>(player_id), max = before.player->vitals.max_health;
        if (r.operation == Operation::RestoreMountHealth) {
            if (!caps.restore_mount_health || !before.player->mount || before.player->mount->id != mount_id) return Result::Cancelled;
            ped = static_cast<int>(mount_id); max = before.player->mount->vitals.max_health;
        } else if (!caps.restore_health) return Result::Rejected;
        if (r.operation == Operation::HealthPercent) {
            if (!caps.health_percent || !std::isfinite(r.value) || r.value < 1 || r.value > 100) return Result::Rejected;
            max = static_cast<int>(std::max(1.0, std::round(static_cast<double>(max)*r.value/100.0)));
        }
        if (!call<I::SET_ENTITY_HEALTH,void>(ped,max,0)) return Result::Failed;
        const auto after = vitals(ped);
        return after && after->health == max ? Result::Confirmed : Result::Returned;
    }
};
}
