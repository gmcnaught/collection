/* season.h - The dates that bring a theme by themselves, and what the Christmas scene shows by the date. No
 * drawing: the rules alone, so that they can be checked on a PC (tests/seasontest.c). */
#ifndef SEASON_H
#define SEASON_H

/* Advent on the day y-m-d: 0 outside it, else its year. From its first Sunday, the fourth before Christmas
 * Day, to 30 December (the year's last day is the new year's). *lit: how many of the four candles burn, one
 * from the first Sunday, one more each Sunday; 4 outside Advent. */
int season_advent(int y, int m, int d, int *lit);
/* the season on that day: 0 none, else a number of its own for each season of each year (the year times 10,
 * plus 1 for Christmas, 2 for the new year's, counted by the year of its 31 December), and *id its theme's id:
 * "christmas" from the first Sunday of Advent to 30 December, "newyear" on 31 December and 1 January */
int season_of(int y, int m, int d, const char **id);
/* the theme a season's number stands for (NULL: none) */
const char *season_theme(int season);
/* the year to show in big at hour hh of that day: the new one in its first hour, else 0 */
int season_big_year(int y, int m, int d, int hh);

#endif
