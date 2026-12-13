#ifndef AGENTGEAR_H
#define AGENTGEAR_H

#include <stddef.h>
#include <stdint.h>

#include "banner.h"
#include "core.h"

#define AGENTGEAR_VERSION "0.1.0"
#define AGENTGEAR_PRO_URL "https://github.com/getagentgear/cli#pro"
#define AGENTGEAR_INSTALL_LINE "curl -fsSL https://getagentgear.com/install.sh | sh"

void agx_report_error(const char *what);
void *agx_xmalloc(size_t size);
char *agx_xstrdup(const char *s);
char *agx_join_path(const char *dir, const char *name);
char *agx_launcher_path(const char *argv0);
int agx_is_executable_file(const char *path);
char *agx_find_claude(const char *self, int *status);
int agx_exec_claude(const char *claude, char *const argv[]);
int agx_uninstall(int argc, char **argv);
int agx_pro_download_install(int argc, char **argv);

typedef struct {
    int (*write)(void *io, const uint8_t *data, size_t len);
    void *io;
    const agx_launch_options *options;
    int debug;
    int stderr_is_tty;
    int header_written;
    int output_errno;
} agx_bridge_sink;

void agx_bridge_event(void *sink, agx_event_kind kind, const uint8_t *data, size_t len);

int agx_terminal_run(const char *claude_path, char *const argv[], const agx_launch_options *options, int debug);

#endif
