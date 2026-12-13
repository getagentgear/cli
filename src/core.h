#ifndef AGENTGEAR_CORE_H
#define AGENTGEAR_CORE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *claude_path;
    const char *header;
    void (*on_banner_removed)(void *ctx, const uint8_t *data, size_t len);
    void *ctx;
    int debug;
    const char *(*header_fn)(void *ctx, const uint8_t *data, size_t len);
} agx_launch_options;

int agx_launch(const agx_launch_options *options, int argc, char **argv);

const char *agx_core_version(void);

#endif
