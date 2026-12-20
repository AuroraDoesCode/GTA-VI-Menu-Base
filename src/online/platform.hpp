#pragma once
#include <filesystem>
#include <string_view>
namespace iv::online {
struct Endpoint;
enum class AppConnectResult { Requested, InvalidAddress, NoAssociation, Failed };
// Ask Windows to hand the selected address to HappinessMP's registered app.
// Requested is shell dispatch success, not proof of connection to the server.
AppConnectResult requestAppConnection(const Endpoint&);
// Only locally constructed official HTTPS URLs are passed here.
bool openOfficialUrl(std::string_view asciiUrl);
bool replaceServerFile(const std::filesystem::path& temporary,const std::filesystem::path& destination);
}
