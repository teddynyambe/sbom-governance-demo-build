/* yocto-hello: a deliberately tiny tool for a Yocto image.
 *
 * It does one thing: hand a one-line script to bash. That makes bash a real runtime dependency,
 * and bash is built somewhere else (the Yocto build site), which is the point of the demo: this
 * project's knowledge graph has to obtain bash's SBOM from the site that builds it.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifndef VERSION
#define VERSION "unknown"
#endif

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        printf("yocto-hello %s\n", VERSION);
        return 0;
    }
    execlp("bash", "bash", "-c",
           "echo \"yocto-hello " VERSION " running under bash $BASH_VERSION\"", (char *)NULL);
    perror("yocto-hello: bash is required");
    return 127;
}
