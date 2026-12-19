#ifndef AURORA_PLUGIN_API_H
#define AURORA_PLUGIN_API_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define AURORA_PLUGIN_ABI 1u
#ifdef _WIN32
#define AURORA_PLUGIN_EXPORT __declspec(dllexport)
#else
#define AURORA_PLUGIN_EXPORT
#endif



typedef struct AuroraPluginV1 {
    uint32_t abi, size;
    char version[32];
    char description[128];
    int (*start)(void);
    int (*stop)(void);
} AuroraPluginV1;
typedef int (*AuroraPluginQueryV1)(AuroraPluginV1* out, uint32_t capacity);
#ifdef __cplusplus
}
#endif
#endif
