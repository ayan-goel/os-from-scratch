#include <stdio.h>
#include <string.h>
#define CHECK(test)                                                                            \
    do {                                                                                       \
        if (!(test)) {                                                                         \
            printf("FS fail %d\n", __LINE__);                                                  \
            return 1;                                                                          \
        }                                                                                      \
    } while (0)
int main(int argc, char **argv) {
    FileInfo st;
    char buf[PATH_LIMIT];
    if (argc == 2 && strcmp(argv[1], "check") == 0) {
        CHECK(stat("/work/new/abc", &st) == 0 && st.size == 5 && st.mtime &&
              (st.mode & 0777) == 0400);
        CHECK(open("/work/new/abc", O_WRONLY) < 0 && open("/work/new/abc", O_RDONLY) >= 0);
        CHECK(stat("/work/sub", &st) < 0);
        puts("PASS tree restored");
        return 0;
    }
    CHECK(!mkdir("work", 0755) && mkdir("work", 0755) < 0);
    CHECK(!mkdir("work/sub", 0755) && !chdir("/work/sub"));
    CHECK(!getcwd(buf) && !strcmp(buf, "/work/sub"));
    int f = open("../sub/file", O_RDWR | O_CREAT);
    CHECK(f >= 0 && write(f, "hello", 5) == 5 && close(f) == 0);
    CHECK(!rename("file", "abc") && rename("/work", "/work/sub/loop") < 0);
    CHECK(!rename("/work/sub", "/work/new") && unlink("/work/new") < 0);
    CHECK(!chmod("abc", 0400) && open("abc", O_WRONLY) < 0);
    int d = open(".", O_DIRECTORY);
    CHECK(d >= 0 && readdir(d, &st) == 1 && !strcmp(st.name, "abc") && readdir(d, &st) == 0);
    CHECK(!chmod(".", 0500) && mkdir("child", 0755) < 0 && !chmod(".", 0755));
    CHECK(!mkdir("child", 0755) && !unlink("child"));
    CHECK(!chdir("/") && !mkdir("full", 0755));
    int n = 0;
    for (; n <= 64; n++) {
        char name[40];
        snprintf(name, sizeof name, "full/file%d", n);
        int fd = open(name, O_CREAT | O_WRONLY);
        if (fd < 0)
            break;
        close(fd);
    }
    CHECK(n > 40 && n < 64);
    for (int i = 0; i < n; i++) {
        char name[40];
        snprintf(name, sizeof name, "full/file%d", i);
        CHECK(!unlink(name));
    }
    CHECK(!unlink("full"));
    puts("PASS hierarchical filesystem");
    return 0;
}
