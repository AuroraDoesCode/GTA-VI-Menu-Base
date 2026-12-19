#include "plugins/plugin_api.h"
#include <cstring>
namespace {
int start() { return 1; }
int stop() { return 1; }
}
extern "C" AURORA_PLUGIN_EXPORT int aurora_plugin_query_v1(AuroraPluginV1* out, uint32_t capacity) {
    if (!out || capacity != sizeof(AuroraPluginV1)) return 0;
    *out = {};
    out->abi = AURORA_PLUGIN_ABI;
    out->size = sizeof(*out);
    std::memcpy(out->version, "1.0.0", sizeof("1.0.0"));
    std::memcpy(out->description, "Aurora standalone example extension", sizeof("Aurora standalone example extension"));
    out->start = start;
    out->stop = stop;
    return 1;
}
