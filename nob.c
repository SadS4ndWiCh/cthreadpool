#define NOB_IMPLEMENTATION
#include "nob.h"

#define BUILD_DIR "bin"

int main(int argc, char **argv) {
    NOB_GO_REBUILD_URSELF(argc, argv);

    if (!nob_mkdir_if_not_exists(BUILD_DIR)) return 1;

    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, "cc");
    nob_cmd_append(&cmd, "-Wall", "-Wextra", "-ggdb");
    nob_cmd_append(&cmd, "main.c");
    nob_cmd_append(&cmd, "-lcurl");
    nob_cmd_append(&cmd, "-o", BUILD_DIR"/thread");

    if (!nob_cmd_run(&cmd)) return 1;

    return 0;
}
