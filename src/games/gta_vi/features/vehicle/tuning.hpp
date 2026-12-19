#pragma once
#include "core/vehicle_tuning.hpp"
#include "tuning_metadata.hpp"
#include <optional>
#include <limits>
namespace aurora::vi::tuning {
using namespace vehicle_tuning;


class Controller {
    struct Original { Target target{}; std::uint32_t slot=0,item=0; };
    std::array<Original,512> originals_{};
    struct Change {std::uint32_t slot=0,before=0,wanted=0;std::uint64_t due=0;unsigned reads=0;bool rollback=false;};
    Change change_{};
    View view_{};
    enum class Batch {None,Upgrade,Restore};
    Batch batch_=Batch::None;
    Slots batch_slots_{};
    std::size_t batch_at_=0;
    bool changed_=false;
    struct PaintScan {bool active=false;std::uint32_t slot=0,rgb=0,best=0,distance=UINT32_MAX;Parts parts{};std::size_t at=0;};
    PaintScan paint_{};
    void reset_counts()noexcept {view_.batch_completed=view_.batch_total=view_.batch_failed=view_.paint_checked=view_.paint_total=0;}
    Original* original(std::uint32_t slot) noexcept {
        for(auto& row:originals_)if(row.target==view_.target&&row.slot==slot)return &row;
        return nullptr;
    }
    bool remember(std::uint32_t slot,std::uint32_t item) noexcept {
        if(original(slot))return true;
        for(auto& row:originals_)if(!row.slot){row={view_.target,slot,item};return true;}
        return false;
    }
    void finish(bool ok,const char* msg) noexcept {
        change_={};view_.message=msg;changed_=true;
        if(batch_!=Batch::None){++view_.batch_completed;if(!ok)++view_.batch_failed;}
        view_.busy=batch_!=Batch::None;
    }
    template<class Port> void refresh(Port& p) noexcept {
        if(!view_.slot)return;
        auto r=p.read(view_.target,view_.slot);
        view_.current_known=r.has_value();view_.item=r.value_or(0);
        const auto* row=original(view_.slot);
        view_.original_known=row!=nullptr;view_.original=row?row->item:0;
    }
    template<class Port> bool start(Port& p,std::uint32_t slot,std::uint32_t wanted,bool restore,std::uint64_t now) noexcept {
        if(!view_.target.valid()||!slot||slot==0x8C570222u||!p.slots(view_.target).contains(slot))return false;
        const auto list=p.parts(view_.target,slot);
        if(!restore&&!list.contains(wanted))return false;
        if(restore){const auto* saved=original(slot);if(!saved||saved->item!=wanted)return false;}
        const auto before=p.read(view_.target,slot);
        view_.slot=slot;view_.parts=list;view_.current_known=before.has_value();view_.item=before.value_or(0);
        const auto* row=original(slot);view_.original_known=row!=nullptr;view_.original=row?row->item:0;
        if(!before)return false;
        if(*before==wanted){finish(true,"Part already in selected slot");return true;}
        if(!remember(slot,*before))return false;
        view_.original_known=true;view_.original=original(slot)->item;

        const bool removed=!*before||p.remove(view_.target,*before);
        const bool fitted=removed&&(!wanted||p.fit(view_.target,wanted));
        change_={slot,*before,wanted,now+500,0,false};
        view_.busy=true;view_.message=fitted?"Part request sent; checking slot":"Part dispatch incomplete; checking slot";
        return true;
    }
public:
    const View& view()const noexcept{return view_;}
    bool take_changed()noexcept{bool result=changed_;changed_=false;return result;}
    void bind(Target target) noexcept {
        if(target==view_.target)return;
        const bool was_busy=view_.busy;
        view_={};view_.target=target;change_={};paint_={};batch_=Batch::None;batch_slots_={};batch_at_=0;
        if(was_busy)view_.message="Vehicle changed; pending tuning stopped (original retained)";
        changed_=true;
    }
    template<class Port> bool inspect(Port& p) noexcept {
        if(view_.busy||!view_.target.valid())return false;
        reset_counts();view_.slots=p.slots(view_.target);view_.slot=0;view_.parts={};view_.current_known=false;view_.original_known=false;
        view_.message=view_.slots.known?"Choose a compatible modification slot":"Live vehicle slots unavailable";
        changed_=true;return view_.slots.known;
    }
    template<class Port> bool select(Port& p,std::uint32_t slot) noexcept {
        if(view_.busy||!view_.slots.contains(slot)||!p.slots(view_.target).contains(slot))return false;
        reset_counts();view_.slot=slot;view_.parts=p.parts(view_.target,slot);refresh(p);
        view_.message=view_.parts.known?"Select a compatible part":"Compatible part list unavailable";changed_=true;return view_.parts.known;
    }
    template<class Port> bool fit(Port& p,std::uint32_t slot,std::uint32_t item,std::uint64_t now) noexcept {
        if(view_.busy||view_.slot!=slot||!view_.parts.contains(item))return false;
        reset_counts();return start(p,slot,item,false,now);
    }
    template<class Port> bool restore(Port& p,std::uint32_t slot,std::uint64_t now) noexcept {
        if(view_.busy||view_.slot!=slot)return false;
        reset_counts();const auto* saved=original(slot);return saved&&start(p,slot,saved->item,true,now);
    }
    template<class Port> bool paint(Port& p,std::uint32_t slot,std::uint32_t rgb) noexcept {
        if(view_.busy||view_.slot!=slot||!tuning_meta::paint_slot(slot)||rgb>0xffffff||!p.slots(view_.target).contains(slot))return false;
        const auto list=p.parts(view_.target,slot);if(!list.known||!list.count||!p.read(view_.target,slot))return false;
        reset_counts();paint_={true,slot,rgb,0,UINT32_MAX,list,0};
        view_.busy=true;view_.paint_total=static_cast<unsigned>(list.count);view_.message="Finding nearest compatible paint";return true;
    }
    template<class Port> bool batch(Port& p,bool restore) noexcept {
        if(view_.busy||!view_.target.valid())return false;
        const auto live=p.slots(view_.target);if(!live.known)return false;
        batch_slots_={};batch_slots_.known=true;
        for(std::size_t i=0;i<live.count;++i){
            const auto slot=live.values[i];
            if((restore?original(slot)!=nullptr:tuning_meta::upgrade_slot(slot))&&!batch_slots_.contains(slot))
                batch_slots_.values[batch_slots_.count++]=slot;
        }
        if(!batch_slots_.count)return false;
        reset_counts();batch_=restore?Batch::Restore:Batch::Upgrade;batch_at_=0;view_.busy=true;view_.batch_completed=0;
        view_.batch_failed=0;view_.batch_total=static_cast<unsigned>(batch_slots_.count);
        view_.message=restore?"Restoring captured originals":"Upgrading compatible performance parts";
        return true;
    }
    template<class Port> void tick(Port& p,std::uint64_t now) noexcept {
        if(!view_.busy)return;
        if(paint_.active){
            for(unsigned step=0;step<32&&paint_.at<paint_.parts.count;++step){
                const auto item=paint_.parts.values[paint_.at++];
                if(auto rgb=p.rgb(item)){
                    auto delta=[&](unsigned shift){const int d=int((*rgb>>shift)&255)-int((paint_.rgb>>shift)&255);return unsigned(d*d);};
                    const auto dist=delta(16)+delta(8)+delta(0);
                    if(dist<paint_.distance){paint_.distance=dist;paint_.best=item;}
                }
                if(!paint_.distance){paint_.at=paint_.parts.count;break;}
            }
            view_.paint_checked=static_cast<unsigned>(paint_.at);
            if(paint_.at>=paint_.parts.count){
                const auto wanted=paint_.best,slot=paint_.slot;paint_={};
                if(!wanted||!start(p,slot,wanted,false,now))finish(false,"No verifiable compatible paint fit");
            }
            return;
        }
        if(!change_.slot){
            if(batch_==Batch::None)return;
            if(batch_at_>=batch_slots_.count){view_.busy=false;batch_=Batch::None;view_.message=view_.batch_failed?"Batch finished with skipped or unconfirmed slots":"Batch verified";changed_=true;return;}
            const auto slot=batch_slots_.values[batch_at_++];
            std::uint32_t wanted=0;unsigned best=0;
            if(batch_==Batch::Restore){const auto* row=original(slot);if(row)wanted=row->item;}
            else {
                const auto parts=p.parts(view_.target,slot);
                if(parts.known)for(std::size_t i=0;i<parts.count;++i)if(auto tier=tuning_meta::rank(parts.values[i]);tier>best){best=tier;wanted=parts.values[i];}

                if(!wanted){finish(false,"Skipped slot without a ranked upgrade");return;}
                if(const auto fitted=p.read(view_.target,slot);fitted&&tuning_meta::rank(*fitted)>best){finish(true,"Existing part has a higher labelled rank");return;}
            }
            if(!start(p,slot,wanted,batch_==Batch::Restore,now))finish(false,"Slot unavailable or incompatible");
            return;
        }
        if(now<change_.due)return;
        const auto got=p.read(view_.target,change_.slot);
        refresh(p);
        if(got&&*got==(change_.rollback?change_.before:change_.wanted)){
            finish(!change_.rollback,change_.rollback?"Fit refused; previous part restored":"Part verified in slot");return;
        }
        if(++change_.reads<3){change_.due=now+500;return;}
        if(!change_.rollback&&got&&!*got&&change_.before){

            p.fit(view_.target,change_.before);change_.rollback=true;change_.reads=0;change_.due=now+500;
            view_.message="Part refused; restoring previous part";return;
        }
        finish(false,!got?"Part result unconfirmed: slot unreadable":change_.rollback?"Previous part restoration not confirmed":"Part not installed; no further writes");
    }
};
}
