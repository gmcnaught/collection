/* insttest.c - Config's install rules on the build machine (install.c itself, included):
 *
 *     insttest ROOT GAME DIR TOOLS [install]
 *
 * ROOT stands for /media/fat/pinedra (its install/ the install folder, ROOT/DIR the game's
 * directory), TOOLS holds an innoextract (the real one, or a script that prints a setup file's
 * listing: tests/hh_install.sh). Prints the plan for GAME: its files, whether it is complete, what
 * is missing; with `install` it then runs it as Config does and prints how it ended. INST_LANG in the
 * environment is the language to take where a setup file holds a file once per language; the plan's
 * languages are printed when there is a choice. */
#include "../install.c"

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: insttest ROOT GAME DIR TOOLS [install]\n");
        return 2;
    }
    static inst_plan p;
    const char *root = argv[1], *game = argv[2];
    install_tools(argv[4]);
    install_language(getenv("INST_LANG"));     /* the language to take where a setup file has several */
    install_scan(root, game, argv[3], &p);
    printf("plan: %d files, %lld bytes, unpack %lld, complete %d, missing '%s', setups %d, unreadable %d\n", p.nfiles,
           p.total, p.unpack, p.complete, p.missing, p.ninst, p.unreadable);
    if (p.nlang) {
        printf("languages:");
        for (int i = 0; i < p.nlang; i++)
            printf(" %s", p.lang[i]);
        printf(", taken %s\n", p.language);
    }
    for (int i = 0; i < p.nfiles; i++) {
        const char *s = p.files[i].src;
        if (!strncmp(s, root, strlen(root)))
            s += strlen(root);
        printf("  %s -> %s\n", s, p.files[i].dst + strlen(root));
    }
    if (*p.ps1_image)
        printf("PlayStation disc: %s%s\n", p.ps1_image, p.ps1_multiple ? " (multiple matches)" : "");
    char w1[512], w2[512];
    int n = install_ways(game, w1, sizeof w1, w2, sizeof w2);
    printf("%s\n1: %s\n%s%s\nabout %d MB\n", install_sold(game), w1, n > 1 ? "2: " : "", n > 1 ? w2 : "", install_size_mb(game));
    if (argc < 6 || !p.complete || (!p.nfiles && !*p.ps1_image))
        return 0;
    install_start(&p, root, 0);
    int last = -1;
    while (atomic_load(&iprog.state) == 1) {
        int ph = atomic_load(&iprog.phase);
        if (ph != last)
            printf("phase %d (%s)\n", last = ph, iprog.current), fflush(stdout);
        usleep(200000);
    }
    printf("state %d, error '%s'\n", atomic_load(&iprog.state), iprog.error);
    return atomic_load(&iprog.state) == 2 ? 0 : 1;
}
