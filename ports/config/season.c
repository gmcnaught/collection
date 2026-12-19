/* season.c - The dates that bring a theme by themselves (season.h). */
#include <stddef.h>

#include "season.h"

/* the weekday of y-m-d, 0 Sunday (Sakamoto's rule; the Gregorian calendar) */
static int weekday(int y, int m, int d)
{
    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    y -= m < 3;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

int season_advent(int y, int m, int d, int *lit)
{
    *lit = 4;
    if (m < 11 || (m == 12 && d == 31))
        return 0;
    int w = weekday(y, 12, 25);
    int fourth = 25 - (w ? w : 7);                          /* the fourth Sunday, 18 to 24 December */
    int first = fourth - 21, day = m == 12 ? d : d - 30;    /* in December's days: November's are 0 and below */
    if (day < first)
        return 0;
    *lit = 1 + (day - first) / 7 > 4 ? 4 : 1 + (day - first) / 7;
    return y;
}

int season_of(int y, int m, int d, const char **id)
{
    int lit;
    *id = NULL;
    if ((m == 12 && d == 31) || (m == 1 && d == 1)) {
        *id = "newyear";
        return (m == 12 ? y : y - 1) * 10 + 2;
    }
    if (season_advent(y, m, d, &lit)) {
        *id = "christmas";
        return y * 10 + 1;
    }
    return 0;
}

const char *season_theme(int season)
{
    return season % 10 == 1 ? "christmas" : season % 10 == 2 ? "newyear" : NULL;
}

int season_big_year(int y, int m, int d, int hh)
{
    return m == 1 && d == 1 && hh == 0 ? y : 0;
}
