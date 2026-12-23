/* Runs lines in the oracle.in format through the port. --compat: exact ReactOS behaviour. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "calc_core.h"
extern int calc_fixes;
int main(int argc, char **argv)
{
    static char line[65536];
    calc_fixes = !(argc > 1 && !strcmp(argv[1], "--compat"));
    while (fgets(line, sizeof(line), stdin)) {
        char *t = strchr(line, ';') + 1;
        core_reset();
        core_set_layout(atoi(line));
        for (t = strtok(t, " \r\n"); t; t = strtok(NULL, " \r\n")) {
            int c, f, to;
            if (*t == 'L') core_set_layout(atoi(t + 1));
            else if (*t == 'G') core_set_grouping(!core_grouping());
            else if (*t == 'S') core_stat_open(1);
            else if (sscanf(t, "K%d,%d,%d", &c, &f, &to) == 3) core_convert(c, f, to);
            else core_press(atoi(t));
            printf("%s|%s|%s\t", core_display(), core_paren(), core_memory());
        }
        putchar('\n');
    }
    return 0;
}
