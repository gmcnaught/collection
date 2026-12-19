/* seasontest.c - The dates that bring a theme by themselves (season.c): Advent's Sundays and its candles, the
 * year's last day, the new year's first hour. On a PC: cc -o seasontest tests/seasontest.c season.c */
#include <stdio.h>
#include <string.h>

#include "../season.h"

static int bad;

static void day(int y, int m, int d, int season, const char *id, int lit)
{
    const char *got;
    int l, s = season_of(y, m, d, &got);
    season_advent(y, m, d, &l);
    if (s != season || (id == NULL) != (got == NULL) || (id && strcmp(id, got)) || l != lit) {
        printf("%04d-%02d-%02d: season %d %s, %d candles; expected %d %s, %d\n", y, m, d, s, got ? got : "-", l, season,
               id ? id : "-", lit);
        bad = 1;
    }
}

int main(void)
{
    /* 2026: Christmas Day a Friday, the Sundays 29 November, 6, 13 and 20 December */
    day(2026, 11, 28, 0, NULL, 4);
    day(2026, 11, 29, 20261, "christmas", 1);
    day(2026, 12, 5, 20261, "christmas", 1);
    day(2026, 12, 6, 20261, "christmas", 2);
    day(2026, 12, 13, 20261, "christmas", 3);
    day(2026, 12, 19, 20261, "christmas", 3);
    day(2026, 12, 20, 20261, "christmas", 4);
    day(2026, 12, 25, 20261, "christmas", 4);
    day(2026, 12, 30, 20261, "christmas", 4);
    day(2026, 12, 31, 20262, "newyear", 4);
    day(2027, 1, 1, 20262, "newyear", 4);
    day(2027, 1, 2, 0, NULL, 4);
    day(2027, 6, 1, 0, NULL, 4);
    /* 2027: Christmas Day a Saturday, the first Sunday 28 November */
    day(2027, 11, 27, 0, NULL, 4);
    day(2027, 11, 28, 20271, "christmas", 1);
    day(2027, 12, 19, 20271, "christmas", 4);
    /* 2028: Christmas Day a Monday, the Sundays 3, 10, 17 and 24 December */
    day(2028, 12, 2, 0, NULL, 4);
    day(2028, 12, 3, 20281, "christmas", 1);
    day(2028, 12, 24, 20281, "christmas", 4);
    /* 2033: Christmas Day a Sunday, the fourth Sunday the 18th, the first 27 November */
    day(2033, 11, 26, 0, NULL, 4);
    day(2033, 11, 27, 20331, "christmas", 1);
    day(2033, 12, 18, 20331, "christmas", 4);
    if (strcmp(season_theme(20261), "christmas") || strcmp(season_theme(20262), "newyear") || season_theme(0)) {
        printf("season_theme: wrong\n");
        bad = 1;
    }
    /* the year in big: the first hour of 1 January alone */
    if (season_big_year(2027, 1, 1, 0) != 2027 || season_big_year(2027, 1, 1, 1) || season_big_year(2026, 12, 31, 23)
        || season_big_year(2027, 1, 2, 0)) {
        printf("season_big_year: wrong\n");
        bad = 1;
    }
    printf(bad ? "seasontest: FAILED\n" : "seasontest: ok\n");
    return bad;
}
