#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv) {
    if (argc != 3 || strcmp(argv[1], "argc") || argv[3])
        return 1;
    char *s = malloc(5000);
    if (!s)
        return 2;
    snprintf(s, 5000, "%s %d %zu %x", argv[2], -7, (size_t)42, 255u);
    if (strcmp(s, "ok -7 42 ff"))
        return 3;
    FILE *f = fopen("trial", "w");
    if (!f || fputs(s, f) < 0 || fclose(f))
        return 4;
    free(s);
    char *copy = calloc(1, 32);
    f = fopen("trial", "r");
    if (!f || fread(copy, 1, 31, f) != 11 || strcmp(copy, "ok -7 42 ff"))
        return 5;
    fclose(f);
    free(copy);
    puts("PASS libc and argv");
    return 0;
}
