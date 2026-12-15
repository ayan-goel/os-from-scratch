#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc < 3)
        return 1;
    char *cmd = argv[1], *path = argv[2];
    int rc = -1;
    if (!strcmp(cmd, "mkdir"))
        rc = mkdir(path, 0755);
    if (!strcmp(cmd, "rm"))
        rc = unlink(path);
    if (!strcmp(cmd, "mv") && argc == 4)
        rc = rename(path, argv[3]);
    if (!strcmp(cmd, "chmod") && argc == 4) {
        unsigned mode = 0;
        if (strlen(path) != 3)
            return 1;
        while (*path) {
            if (*path < '0' || *path > '7')
                return 1;
            mode = 8 * mode + *path++ - '0';
        }
        rc = chmod(argv[3], mode);
    }
    FileInfo st;
    if (!strcmp(cmd, "ls")) {
        int f = open(path, O_DIRECTORY);
        if (f >= 0) {
            while (readdir(f, &st) > 0)
                printf("%s%s\n", st.name, st.mode & MODE_DIR ? "/" : "");
            return close(f);
        }
    }
    if (!strcmp(cmd, "stat") && !stat(path, &st)) {
        unsigned b = st.mode;
        printf("%s mode %u%u%u size %zu mtime %zu\n", st.name, b >> 6 & 7, b >> 3 & 7, b & 7,
               st.size, st.mtime);
        return 0;
    }
    printf("%s %s\n", cmd, rc ? "failed" : "OK");
    return rc;
}
