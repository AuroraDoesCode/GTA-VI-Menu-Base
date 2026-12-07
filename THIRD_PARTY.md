# Dependencies and attribution

- Dear ImGui v1.91.9b, by Omar Cornut and contributors, MIT licence. Fetched at configure time from https://github.com/ocornut/imgui/tree/v1.91.9b ; upstream licence: https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt . The Windows and DX12 backends are used without modification.
- Lua 5.4.8, PUC-Rio, MIT licence. Fetched at configure time from https://www.lua.org/ftp/lua-5.4.8.tar.gz ; licence is in its distribution and https://www.lua.org/license.html .
- The default sidebar atlas is the previous AuroraVI project's custom artwork, supplied earlier in this conversation. It is not a system font or a game texture.
- The earlier Menyoo-derived Rust source remains a separate reference, with its existing licence and attribution. This project does not include its code. No licence is asserted on behalf of the user for the newly written application code. Review the dependency licences before distributing compiled binaries.
- For the optional in-game host, the archived Menyoo-derived AuroraVI loader was consulted for DXGI export names and COM interface slot numbers only. The new C++ host is independently implemented; the archived reference retains its original licences and credits.

- Native discovery and call-context design references: user-supplied GTAVI Native Database (RAGEngineer & Contributors), ViceHook and GTAVI Master. Their MIT licence notices are retained verbatim under `licenses/`. The candidate extraction heuristic and context layout are based on the observations in those projects; Aurora's bounded scanner, mock backend, queue and diagnostics are independently implemented. No native database, generated wrapper catalogue, GPL project code or game files are redistributed.

Independent host v0.3.2: late graphics method discovery and command-queue observation architecture informed by KillianG's GTA6 Mod SDK (MIT; `licenses/GTA6-Mod-SDK-MIT.txt`). No SDK host or trainer source is bundled. MinHook v1.3.4 is fetched by CMake for the independent host only; upstream licence applies.
