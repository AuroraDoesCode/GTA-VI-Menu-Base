void Dashboard::draw_vi_banking() {
    namespace bank=aurora::vi::banking;
    const auto s=game_?game_->vi_banking_status():bank::Status{};
    section("Banking", "Live balances for the active protagonist; whole in-game dollars.");
    if(s.available){
        char cash[48]{},account[48]{};
        std::snprintf(cash,sizeof(cash),"$%lld",static_cast<long long>(s.balances.wallet));
        std::snprintf(account,sizeof(account),"$%lld",static_cast<long long>(s.balances.bank));
        metric_pair("WALLET",cash,"BANK TOTAL",account,ImGui::GetColorU32(ImGuiCol_Text));
        ImGui::Text("Stash: $%lld",static_cast<long long>(s.balances.stash));
        ImGui::Text("Total (game getter): $%lld",static_cast<long long>(s.balances.total));
        note("Bank total may include savings. Individual savings balances are not identified.");
    }else note("Waiting for player and banking engine.");
    section("Currency transactions");
    const char* accounts[]={"Wallet","BuckMe (bank)"};
    if(ImGui::Combo("Account",&vi_bank_account_,accounts,2))vi_bank_refused_=false;
    const auto account=vi_bank_account_==0?bank::Account::Wallet:bank::Account::Bank;
    const auto cap=bank::limit(account);
    const std::int64_t step=100, fast_step=1000;
    ImGui::InputScalar("Amount / target ($)",ImGuiDataType_S64,&vi_bank_amount_,&step,&fast_step);
    vi_bank_amount_=std::clamp<std::int64_t>(vi_bank_amount_,1,cap);
    const bool ready=(account==bank::Account::Wallet?s.wallet_available:s.bank_available);
    ImGui::BeginDisabled(!ready||s.busy);
    if(ImGui::Button("Add money",{-1,0}))
        vi_bank_refused_=!game_->request_vi_banking({account,bank::Operation::Add,vi_bank_amount_});
    if(ImGui::Button("Top up to target",{-1,0}))
        vi_bank_refused_=!game_->request_vi_banking({account,bank::Operation::TopUp,vi_bank_amount_});
    ImGui::EndDisabled();
    note("Adds new funds using the game's currency transaction. Top-up only increases the balance. Game account limits apply.");
    if(s.busy)note("Transaction pending; wait for balance readback.");
    else if(s.available&&!ready)note("Selected transaction route unavailable or another inventory operation is pending.");
    if(vi_bank_refused_)note("Request refused; wait for the active inventory and other transactions.");
    ImGui::TextWrapped("%s",s.message);
    if(s.before>=0&&s.after>=0){
        ImGui::Text("Last request (%s): $%lld -> $%lld",s.account==bank::Account::Wallet?"Wallet":"Bank",
            static_cast<long long>(s.before),static_cast<long long>(s.after));
        if(s.accepted>0)ImGui::Text("Submitted credit: $%lld",static_cast<long long>(s.accepted));
    }
    note("Withdrawals and transfers remain in the game's ATM. No raw balance edits or ATM-unlock patches.");
}
