#pragma once
namespace aurora {



bool start_rdr2_live_provider(void (*log)(const char*) noexcept) noexcept;
void stop_rdr2_live_provider() noexcept;
}
