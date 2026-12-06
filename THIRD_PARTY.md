# Dependencies and attribution

- Dear ImGui v1.91.9b, by Omar Cornut and contributors, MIT licence. Fetched at configure time from https://github.com/ocornut/imgui/tree/v1.91.9b ; upstream licence: https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt . The Windows and DX12 backends are used without modification.
- Lua 5.4.8, PUC-Rio, MIT licence. Fetched at configure time from https://www.lua.org/ftp/lua-5.4.8.tar.gz ; licence is in its distribution and https://www.lua.org/license.html .
- The default sidebar atlas is the previous AuroraVI project's custom artwork, supplied earlier in this conversation. It is not a system font or a game texture.
- The earlier Menyoo-derived Rust source remains a separate reference, with its existing licence and attribution. This project does not include its code. No licence is asserted on behalf of the user for the newly written application code. Review the dependency licences before distributing compiled binaries.
- For the optional in-game host, the archived Menyoo-derived AuroraVI loader was consulted for DXGI export names and COM interface slot numbers only. The new C++ host is independently implemented; the archived reference retains its original licences and credits.
