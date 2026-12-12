/* ota-agent: a mock of an over-the-air update agent for a vehicle computer.
 *
 * It follows the usual pattern for embedded updates, in miniature:
 *   1. the update bundle's manifest must carry a valid signature (checked with openssl);
 *   2. the payload must have the SHA-256 digest the signed manifest names;
 *   3. the payload is unpacked into the slot that is NOT running (A/B slots);
 *   4. a pre-install and a post-install hook run in bash;
 *   5. only if the post-install health check passes does the new slot become the active one.
 *      Otherwise the active slot is left as it was, which is the rollback.
 *
 * Nothing read from the bundle is ever passed to a shell. Programs are started with an
 * argument list, and the hooks are the agent's own files, not the bundle's.
 *
 * bash and openssl are real runtime dependencies. On a vehicle both come from the platform
 * image, which is built at another site.
 */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef VERSION
#define VERSION "unknown"
#endif
#ifndef SHARE_DIR
#define SHARE_DIR "."
#endif

#define FIELD 256

struct manifest {
    char component[FIELD];
    char version[FIELD];
    char payload[FIELD];
    char sha256[FIELD];
};

static void path(char *out, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out, PATH_MAX, fmt, ap);
    va_end(ap);
    if (n < 0 || n >= PATH_MAX) {
        fprintf(stderr, "ota-agent: path too long\n");
        exit(2);
    }
}

/* Run a program with an argument list (no shell). If `output` is given, the first line the
 * program prints is copied into it. Returns the exit status, or -1. */
static int run(char *const argv[], char *output, size_t size, int quiet) {
    int fds[2];
    if (output && pipe(fds) != 0)
        return -1;
    fflush(NULL); /* so the child does not print this process's pending output again */
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (output) {
            close(fds[0]);
            dup2(fds[1], STDOUT_FILENO);
            close(fds[1]);
        } else if (quiet) {
            if (!freopen("/dev/null", "w", stdout) || !freopen("/dev/null", "w", stderr))
                _exit(127);
        }
        execvp(argv[0], argv);
        fprintf(stderr, "ota-agent: cannot run %s: %s\n", argv[0], strerror(errno));
        _exit(127);
    }
    if (output) {
        close(fds[1]);
        FILE *in = fdopen(fds[0], "r");
        output[0] = '\0';
        if (in) {
            if (fgets(output, (int)size, in))
                output[strcspn(output, "\r\n")] = '\0';
            char rest[256];
            while (fgets(rest, sizeof rest, in))
                ;
            fclose(in);
        }
    }
    int status;
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

/* Names from the manifest end up in file paths and in the hooks' environment. */
static int plain(const char *s) {
    if (!*s || s[0] == '.' || s[0] == '-')
        return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && !strchr("._-+", *s))
            return 0;
    return 1;
}

static int read_manifest(const char *file, struct manifest *m) {
    FILE *in = fopen(file, "r");
    if (!in)
        return -1;
    memset(m, 0, sizeof *m);
    char line[1024];
    while (fgets(line, sizeof line, in)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#')
            continue;
        *eq = '\0';
        char *field = !strcmp(line, "component") ? m->component
                    : !strcmp(line, "version")   ? m->version
                    : !strcmp(line, "payload")   ? m->payload
                    : !strcmp(line, "sha256")    ? m->sha256 : NULL;
        if (field)
            snprintf(field, FIELD, "%s", eq + 1);
    }
    fclose(in);
    return plain(m->component) && plain(m->version) && plain(m->payload) && strlen(m->sha256) == 64 ? 0 : -1;
}

static char active_slot(const char *root) {
    char file[PATH_MAX];
    path(file, "%s/active", root);
    FILE *in = fopen(file, "r");
    if (!in)
        return '-';
    int c = fgetc(in);
    fclose(in);
    return c == 'a' || c == 'b' ? (char)c : '-';
}

static void slot_contents(const char *root, char slot, char *out, size_t size) {
    char file[PATH_MAX];
    path(file, "%s/slots/%c/.ota-installed", root, slot);
    FILE *in = fopen(file, "r");
    snprintf(out, size, "empty");
    if (!in)
        return;
    if (fgets(out, (int)size, in))
        out[strcspn(out, "\r\n")] = '\0';
    fclose(in);
}

static int status(const char *root) {
    char active = active_slot(root), what[FIELD];
    printf("ota-agent %s, vehicle root %s\n", VERSION, root);
    for (char slot = 'a'; slot <= 'b'; slot++) {
        slot_contents(root, slot, what, sizeof what);
        printf("  slot %c  %-32s %s\n", slot, what, slot == active ? "ACTIVE" : "");
    }
    return 0;
}

static int hook(const char *name, const struct manifest *m, char slot, const char *slot_dir) {
    char script[PATH_MAX];
    const char *dir = getenv("OTA_HOOKS");
    path(script, "%s/%s.sh", dir ? dir : SHARE_DIR "/hooks", name);
    setenv("OTA_COMPONENT", m->component, 1);
    setenv("OTA_VERSION", m->version, 1);
    setenv("OTA_SLOT_DIR", slot_dir, 1);
    char slot_name[2] = {slot, '\0'};
    setenv("OTA_SLOT", slot_name, 1);
    char *argv[] = {"bash", script, NULL};
    return run(argv, NULL, 0, 0);
}

static int apply(const char *bundle, const char *root, const char *key) {
    char manifest_file[PATH_MAX], signature[PATH_MAX], payload[PATH_MAX];
    struct manifest m;
    path(manifest_file, "%s/manifest", bundle);
    path(signature, "%s/manifest.sig", bundle);
    if (read_manifest(manifest_file, &m) != 0) {
        fprintf(stderr, "REFUSED  %s has no usable manifest\n", bundle);
        return 1;
    }
    printf("bundle    %s %s\n", m.component, m.version);

    /* 1. The manifest must be signed by the key this agent trusts. */
    char *verify[] = {"openssl", "dgst", "-sha256", "-verify", (char *)key,
                      "-signature", signature, manifest_file, NULL};
    if (run(verify, NULL, 0, 1) != 0) {
        fprintf(stderr, "REFUSED  the manifest's signature does not verify under %s\n", key);
        return 1;
    }
    printf("verified  manifest signature (openssl)\n");

    /* 2. The payload must be the one the signed manifest names. */
    path(payload, "%s/%s", bundle, m.payload);
    char digest[256];
    char *sum[] = {"openssl", "dgst", "-sha256", "-r", payload, NULL};
    if (run(sum, digest, sizeof digest, 0) != 0 || strncmp(digest, m.sha256, 64) != 0) {
        fprintf(stderr, "REFUSED  the payload does not have the SHA-256 digest in the signed manifest\n");
        return 1;
    }
    printf("verified  payload digest %.16s...\n", m.sha256);

    /* 3. Install into the slot that is not running. */
    char active = active_slot(root);
    char target = active == 'a' ? 'b' : 'a';
    char slots[PATH_MAX], slot_dir[PATH_MAX];
    path(slots, "%s/slots", root);
    path(slot_dir, "%s/slots/%c", root, target);
    char *mkdir_p[] = {"mkdir", "-p", slots, NULL};
    if (run(mkdir_p, NULL, 0, 0) != 0)
        return 1;

    if (hook("pre-install", &m, target, slot_dir) != 0) {
        fprintf(stderr, "ABORTED  the pre-install hook failed; nothing was changed\n");
        return 1;
    }
    char *clear[] = {"rm", "-rf", slot_dir, NULL};
    char *make[] = {"mkdir", "-p", slot_dir, NULL};
    char *unpack[] = {"tar", "-xf", payload, "-C", slot_dir, NULL};
    if (run(clear, NULL, 0, 0) != 0 || run(make, NULL, 0, 0) != 0 || run(unpack, NULL, 0, 0) != 0) {
        fprintf(stderr, "ABORTED  could not unpack the payload into slot %c\n", target);
        return 1;
    }
    char record[PATH_MAX];
    path(record, "%s/.ota-installed", slot_dir);
    FILE *out = fopen(record, "w");
    if (!out)
        return 1;
    fprintf(out, "%s %s\n", m.component, m.version);
    fclose(out);
    printf("installed %s %s into slot %c\n", m.component, m.version, target);

    /* 4. Switch only if the new slot passes its health check. */
    if (hook("post-install", &m, target, slot_dir) != 0) {
        if (active == '-')
            fprintf(stderr, "ROLLED BACK  the health check failed; no slot was made active\n");
        else
            fprintf(stderr, "ROLLED BACK  the health check failed; slot %c stays active\n", active);
        return 1;
    }
    char active_file[PATH_MAX], temporary[PATH_MAX];
    path(active_file, "%s/active", root);
    path(temporary, "%s/active.new", root);
    out = fopen(temporary, "w");
    if (!out)
        return 1;
    fprintf(out, "%c\n", target);
    fclose(out);
    if (rename(temporary, active_file) != 0)
        return 1;
    printf("ACTIVE    slot %c (%s %s)\n", target, m.component, m.version);
    return 0;
}

static void usage(void) {
    fprintf(stderr,
            "usage: ota-agent apply <bundle directory> [--root DIR] [--key PUBLIC-KEY.pem]\n"
            "       ota-agent status [--root DIR]\n"
            "       ota-agent --version\n"
            "The vehicle root defaults to $OTA_ROOT, the key to $OTA_KEY.\n");
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0); /* keep the agent's lines in order with the hooks' lines */
    if (argc > 1 && !strcmp(argv[1], "--version")) {
        printf("ota-agent %s\n", VERSION);
        return 0;
    }
    const char *root = getenv("OTA_ROOT"), *key = getenv("OTA_KEY"), *bundle = NULL;
    static char default_root[PATH_MAX];
    if (!root) {
        const char *home = getenv("HOME");
        path(default_root, "%s/.local/share/ota-agent/vehicle", home ? home : ".");
        root = default_root;
    }
    if (!key)
        key = SHARE_DIR "/update-signing.pub";
    if (argc < 2) {
        usage();
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--root") && i + 1 < argc)
            root = argv[++i];
        else if (!strcmp(argv[i], "--key") && i + 1 < argc)
            key = argv[++i];
        else if (!bundle && argv[i][0] != '-')
            bundle = argv[i];
        else {
            usage();
            return 2;
        }
    }
    if (!strcmp(argv[1], "status"))
        return status(root);
    if (!strcmp(argv[1], "apply") && bundle)
        return apply(bundle, root, key);
    usage();
    return 2;
}
