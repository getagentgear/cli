#ifdef __linux__
#define _GNU_SOURCE
#endif
#include "agentgear.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static char *find_pro(void);

/* Pro's version from the first line of `pro --version` ("AgentGear Pro 0.3.0 (core 0.5.0)"), read
 * with a short time limit so a broken Pro never holds up `agx -v`. Fills out with "" when unknown. */
static void pro_version(const char *pro, char *out, size_t cap)
{
    out[0] = '\0';
    int fds[2];
    if (pipe(fds) != 0) {
        return;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return;
    }
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        dup2(fds[1], STDOUT_FILENO);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
        }
        close(fds[0]);
        close(fds[1]);
        execl(pro, pro, "--version", (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    char buf[256];
    size_t got = 0;
    struct pollfd pfd = { fds[0], POLLIN, 0 };
    while (got < sizeof buf - 1 && poll(&pfd, 1, 3000) > 0) {
        ssize_t n = read(fds[0], buf + got, sizeof buf - 1 - got);
        if (n <= 0) {
            break;
        }
        got += (size_t)n;
    }
    buf[got] = '\0';
    close(fds[0]);
    if (waitpid(pid, NULL, WNOHANG) == 0) {
        kill(pid, SIGKILL);
    }
    waitpid(pid, NULL, 0);
    const char *prefix = "AgentGear Pro ";
    if (strncmp(buf, prefix, strlen(prefix)) == 0) {
        size_t n = strcspn(buf + strlen(prefix), " \n");
        snprintf(out, cap, "%.*s", (int)n, buf + strlen(prefix));
    }
}

static int print_version(const char *argv0, const char *version_arg)
{
    char *self = agx_launcher_path(argv0);
    int status = 0;
    char *claude = agx_find_claude(self, &status);
    if (claude == NULL && status != 0) {
        return status;
    }
    printf("AgentGear %s\n", AGENTGEAR_VERSION);
    printf("  %-14s%s\n", "launcher:", self != NULL ? self : argv0);
    char *pro = find_pro();
    if (pro != NULL) {
        char version[64];
        pro_version(pro, version, sizeof version);
        const char *home = getenv("HOME");
        size_t home_len = home != NULL ? strlen(home) : 0;
        int under_home = home_len > 0 && strncmp(pro, home, home_len) == 0 && pro[home_len] == '/';
        printf("  %-14s%s (%s%s)\n", "pro:", version[0] != '\0' ? version : "installed, version unknown",
               under_home ? "~" : "", under_home ? pro + home_len : pro);
        free(pro);
    } else {
        printf("  %-14s%s\n", "pro:", "not installed (" AGENTGEAR_PRO_URL ")");
    }
    printf("  %-14s%s\n", "claude code:", claude != NULL ? claude : "not found");
    if (fflush(stdout) != 0) {
        agx_report_error("write stdout");
        return 1;
    }
    if (claude == NULL) {
        return 0;
    }
    char *child_argv[3] = { claude, (char *)version_arg, NULL };
    return agx_exec_claude(claude, child_argv);
}

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

/* "+zai": a whole word of 1 to 32 characters from a-z, 0-9 and -. Anything else that starts with
 * "+", such as "+1, go ahead", is an ordinary argument for Claude Code. */
static int is_provider_word(const char *word)
{
    size_t len = strlen(word);
    if (len < 2 || len > 33 || word[0] != '+' || word[1] == '-') {
        return 0;
    }
    for (size_t i = 1; i < len; i++) {
        char c = word[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) {
            return 0;
        }
    }
    return 1;
}

static int is_pro_word(const char *word)
{
    static const char *const words[] = { "pro", "profile", "header", "sync", "--profile", "provider" };
    if (word[0] == '@' || is_provider_word(word)) {
        return 1;
    }
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strcmp(word, words[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static void print_update_nudge(void)
{
    fprintf(stderr, "agentgear: the free launcher does not update itself.\n"
                    "Updating is part of AgentGear Pro. See %s\n"
                    "To update the free launcher, run the install command again: %s\n",
            AGENTGEAR_PRO_URL, AGENTGEAR_INSTALL_LINE);
}

/* What a Pro word needs, for the nudge: "@work" needs profiles. NULL when there is nothing to name. */
static const char *pro_feature(const char *word)
{
    if (word[0] == '@' || strcmp(word, "profile") == 0 || strcmp(word, "--profile") == 0) {
        return "profiles";
    }
    if (is_provider_word(word) || strcmp(word, "provider") == 0) {
        return "providers";
    }
    if (strcmp(word, "header") == 0) {
        return "the header line";
    }
    if (strcmp(word, "sync") == 0) {
        return "config sync";
    }
    return NULL;
}

static void print_pro_nudge(const char *word)
{
    const char *feature = pro_feature(word);
    if (strcmp(word, "pro") == 0) {
        fprintf(stderr, "agentgear: 'pro' is part of AgentGear Pro.");
    } else if (feature != NULL) {
        fprintf(stderr, "agentgear: '%s' needs AgentGear Pro (%s).", word, feature);
    } else {
        fprintf(stderr, "agentgear: '%s' needs AgentGear Pro.", word);
    }
    fprintf(stderr, " Pay what you want, from 5 USD, once: %s\n"
                    "After buying, run: agx pro install\n",
            AGENTGEAR_PRO_URL);
}

/* agx help: a short screen of what the free launcher and Pro add. `agx --help` stays Claude Code's. */
static int print_help(void)
{
    printf("AgentGear %s: starts Claude Code without its banner.\n"
           "\n"
           "agx [claude-code args]     start Claude Code (arguments go to Claude Code)\n"
           "agx -v                     versions and paths\n"
           "agx memory setup           turn on the local memory for Claude Code\n"
           "agx-memory --help          the memory's own commands\n"
           "agx uninstall              remove AgentGear\n"
           "\n"
           "With AgentGear Pro (from 5 USD, %s):\n"
           "agx @work                  start Claude Code with a profile\n"
           "agx +zai                   use another provider for one session\n"
           "agx profile | provider | header | sync | update\n"
           "agx pro install            install Pro with your licence key\n"
           "\n"
           "Docs: https://getagentgear.com/docs\n",
           AGENTGEAR_VERSION, AGENTGEAR_PRO_URL);
    if (fflush(stdout) != 0) {
        agx_report_error("write stdout");
        return 1;
    }
    return 0;
}

static int run_downloaded_pro(char **argv)
{
    const char *file = argv[3];
    struct stat st;
    if (stat(file, &st) != 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "agentgear: %s is not a file.\n", file);
        return 1;
    }
    if (access(file, X_OK) != 0 && chmod(file, st.st_mode | S_IXUSR) != 0) {
        agx_report_error("chmod");
        return 1;
    }
    if (setenv("AGENTGEAR_CORE_VERSION", AGENTGEAR_VERSION, 1) != 0) {
        agx_report_error("setenv");
        return 1;
    }
    return agx_exec_claude(file, argv);
}

/* agx pro install with no file: download Pro for this machine with a licence key, then install it. */
static int is_download_install(char **argv)
{
    if (strcmp(argv[1], "pro") != 0 || argv[2] == NULL || strcmp(argv[2], "install") != 0) {
        return 0;
    }
    for (int i = 3; argv[i] != NULL; i++) {
        if (argv[i][0] != '-' && !(i > 3 && strcmp(argv[i - 1], "--key") == 0)) {
            return 0;
        }
    }
    return 1;
}

static int is_first_install(char **argv)
{
    return strcmp(argv[1], "pro") == 0 && argv[2] != NULL && strcmp(argv[2], "install") == 0
           && argv[3] != NULL && argv[3][0] != '-';
}

static char *find_pro(void)
{
    const char *forced = getenv("AGENTGEAR_PRO_PATH");
    char *pro = NULL;
    if (forced != NULL && forced[0] != '\0') {
        pro = agx_xstrdup(forced);
    } else {
        const char *home = getenv("HOME");
        if (home != NULL && home[0] != '\0') {
            pro = agx_join_path(home, ".agentgear/pro");
        }
    }
    if (pro != NULL && !agx_is_executable_file(pro)) {
        free(pro);
        pro = NULL;
    }
    return pro;
}

static int run_pro(int argc, char **argv)
{
    char *pro = find_pro();
    if (pro == NULL) {
        if (is_first_install(argv)) {
            return run_downloaded_pro(argv);
        }
        if (is_download_install(argv)) {
            return agx_pro_download_install(argc, argv);
        }
        print_pro_nudge(argv[1]);
        return 2;
    }
    if (setenv("AGENTGEAR_CORE_VERSION", AGENTGEAR_VERSION, 1) != 0) {
        agx_report_error("setenv");
        return 1;
    }
    return agx_exec_claude(pro, argv);
}

/* `agx memory` without Pro: the verbs of the free agx-memory program. With Pro installed, Pro gets
 * the whole command (it adds connect, use, the screen and the rest, and hands these verbs on). */
static const char *const MEMORY_FREE_VERBS[] = { "search", "show", "forget", "stats", "export", "import", "serve", "setup", "help" };

static char *find_agx_memory(const char *argv0)
{
    const char *forced = getenv("AGENTGEAR_MEMORY_PATH");
    if (forced != NULL && forced[0] != '\0') {
        return agx_xstrdup(forced);
    }
    char *self = agx_launcher_path(argv0);
    if (self != NULL) {
        char *slash = strrchr(self, '/');
        if (slash != NULL) {
            *slash = '\0';
            char *next_to_agx = agx_join_path(self, "agx-memory");
            free(self);
            if (agx_is_executable_file(next_to_agx)) {
                return next_to_agx;
            }
            free(next_to_agx);
        } else {
            free(self);
        }
    }
    const char *home = getenv("HOME");
    if (home != NULL && home[0] != '\0') {
        char *own = agx_join_path(home, ".agentgear/bin/agx-memory");
        if (agx_is_executable_file(own)) {
            return own;
        }
        free(own);
    }
    return NULL;
}

static int run_memory(int argc, char **argv)
{
    char *pro = find_pro();
    if (pro != NULL) {
        free(pro);
        return run_pro(argc, argv);
    }
    int free_verb = argc == 2;
    for (size_t i = 0; argc > 2 && i < sizeof MEMORY_FREE_VERBS / sizeof MEMORY_FREE_VERBS[0]; i++) {
        free_verb = free_verb || strcmp(argv[2], MEMORY_FREE_VERBS[i]) == 0;
    }
    if (!free_verb) {
        print_pro_nudge("agx memory");
        return 2;
    }
    char **args = agx_xmalloc(sizeof(char *) * ((size_t)argc + 1));
    args[0] = "agx-memory";
    args[1] = argc == 2 ? "help" : argv[2];
    for (int i = 3; i < argc; i++) {
        args[i - 1] = argv[i];
    }
    args[argc > 2 ? argc - 1 : 2] = NULL;
    char *program = find_agx_memory(argv[0]);
    if (program != NULL) {
        execv(program, args);
    } else {
        execvp("agx-memory", args);
    }
    fprintf(stderr, "agentgear: agx-memory is not installed. It comes with the free install: %s\n", AGENTGEAR_INSTALL_LINE);
    free(program);
    free(args);
    return 1;
}

/* agx update belongs to Pro. With Pro installed it runs `pro update`, which checks the licence first;
 * without Pro it prints the nudge. Run through sudo it would change root's files, so it refuses. */
static int run_update(int argc, char **argv)
{
    char *pro = find_pro();
    if (pro == NULL) {
        print_update_nudge();
        return 2;
    }
    const char *sudo_user = getenv("SUDO_USER");
    if (geteuid() == 0 && sudo_user != NULL && sudo_user[0] != '\0') {
        fprintf(stderr, "agentgear: run agx update without sudo; Pro keeps its files in your home folder.\n");
        free(pro);
        return 1;
    }
    if (setenv("AGENTGEAR_CORE_VERSION", AGENTGEAR_VERSION, 1) != 0) {
        agx_report_error("setenv");
        free(pro);
        return 1;
    }
    char **pro_argv = agx_xmalloc(sizeof(char *) * ((size_t)argc + 3));
    pro_argv[0] = argv[0];
    pro_argv[1] = "pro";
    pro_argv[2] = "update";
    for (int i = 2; i < argc; i++) {
        pro_argv[i + 1] = argv[i];
    }
    pro_argv[argc + 1] = NULL;
    return agx_exec_claude(pro, pro_argv);
}

/* A plain launch goes to Pro when it is installed, so the profile and header settings apply.
 * If Pro cannot be started, say so and carry on as the free launcher. */
static void hand_plain_launch_to_pro(char **argv)
{
    char *pro = find_pro();
    if (pro == NULL || setenv("AGENTGEAR_CORE_VERSION", AGENTGEAR_VERSION, 1) != 0) {
        free(pro);
        return;
    }
    execv(pro, argv);
    agx_report_error("exec pro");
    free(pro);
}

int main(int argc, char **argv)
{
    const char *argv0 = argc > 0 ? argv[0] : "claude";

    if (argc >= 2) {
        if (strcmp(base_name(argv0), "agx") == 0 && strcmp(argv[1], "update") == 0) {
            return run_update(argc, argv);
        }
        if (strcmp(base_name(argv0), "agx") == 0 && strcmp(argv[1], "uninstall") == 0) {
            return agx_uninstall(argc, argv);
        }
        /* Answered here, before Pro, so the screen is the same with Pro installed. `claude help` and
         * `agx help <more words>` still go to Claude Code. */
        if (strcmp(base_name(argv0), "agx") == 0 && argc == 2 && strcmp(argv[1], "help") == 0) {
            return print_help();
        }
        if (is_pro_word(argv[1])) {
            return run_pro(argc, argv);
        }
        if (strcmp(argv[1], "memory") == 0) {
            return run_memory(argc, argv);
        }
    }

    if (argc == 2 && (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0)) {
        return print_version(argv0, argv[1]);
    }

    hand_plain_launch_to_pro(argv);
    agx_launch_options options = { NULL, NULL, NULL, NULL, 0, NULL };
    return agx_launch(&options, argc, argv);
}
