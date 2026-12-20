#pragma once
#include <cstdint>
#include <chrono>
#include <vector>
#include <optional>
#include <string>
#include <string_view>

namespace iv::online {
struct Endpoint {
    std::string host;
    unsigned port{9999};
    bool operator==(const Endpoint&) const = default;
};
struct ServerInfo {
    std::string name, version;
    unsigned episode{}, players{}, maxPlayers{};
    std::optional<std::uint64_t> downloadSize;
};
struct QueryResult {
    std::optional<ServerInfo> info;
    std::string error;
    unsigned responseMs{}; // HTTP request duration, NOT in-game ping.
};
// Public master-list metadata is distinct from an individually queried server.
struct DirectoryServer {
    Endpoint endpoint;
    ServerInfo info;
    std::string description, joinName;
    std::vector<std::string> tags, languages;
    bool verified{}, official{};
};
struct DirectorySnapshot {
    std::string generatedAt;
    std::vector<DirectoryServer> servers;
};
struct DirectoryResult {
    std::optional<DirectorySnapshot> snapshot;
    std::string error;
};
struct ServerRow {
    Endpoint endpoint;
    std::optional<ServerInfo> info; // separately queried server status
    std::optional<DirectoryServer> listing; // last successful public directory
    std::string error;
    unsigned responseMs{};
    std::chrono::steady_clock::time_point queried{};
    bool favourite{}, manual{};
    const ServerInfo* displayInfo() const {
        return listing?&listing->info:info?&*info:nullptr;
    }
};
inline constexpr auto directoryInterval=std::chrono::seconds(30);
inline constexpr std::size_t directoryMaxBytes=4*1024*1024;
inline constexpr std::size_t directoryMaxRows=2048;
std::optional<DirectorySnapshot> parseDirectory(std::string_view json,std::string& error);
// Replace public rows on successful refresh, preserving manually added addresses, favourites and direct-query state.
void mergeDirectory(std::vector<ServerRow>& rows,DirectorySnapshot snapshot);
bool directoryRefreshDue(std::chrono::steady_clock::time_point last,std::chrono::steady_clock::time_point now);
std::string joinUrl(const Endpoint&);
// Registered HappinessMP app protocol, not a network connection API.
std::string appConnectUri(const Endpoint&);
DirectoryResult fetchDirectory(); // platform implementation; worker thread only
std::optional<Endpoint> endpoint(std::string_view host,int port);
std::string address(const Endpoint&);
std::optional<ServerInfo> parseQuery(std::string_view json,std::string& error);
QueryResult query(const Endpoint&); // platform implementation; run only on worker
}
