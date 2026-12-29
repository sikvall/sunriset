/* SPDX-License-Identifier: MIT */
/**
 * @file map.c
 * @brief High-resolution Unicode half-block world greyline & terminator map.
 *
 * Renders a 76x36 equirectangular world map into 18 terminal rows using
 * Unicode half-block characters (U+2580) with 256-color ANSI shading for
 * daylight, civil twilight, nautical twilight, and night, plus a crisp
 * monochrome Unicode fallback when --no-color or non-TTY output is used.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cli.h"

#define MAP_W		76
#define MAP_H		36
#define MAP_ROWS	(MAP_H / 2)
#define DEG_TO_RAD	0.017453292519943295769236907684886
#define RAD_TO_DEG	57.295779513082320876798154814105

/**
 * @brief 76x36 equirectangular world land mask ('#' = land, '.' = ocean).
 *
 * Columns span longitude -180..+180 deg (~4.74 deg/col).
 * Rows span latitude +90..-90 deg (5.0 deg/row).
 */
static const char *const world_mask[MAP_H] = {
	"............................................................................",
	"............................#####...........................................",
	"........................##########..........................................",
	".............#####..#....#########.....................###########..........",
	"...###############...###..######.........#################################..",
	"...################........###..........##.###############################..",
	"...##....#########...####............#..##.##############################...",
	"...........###############..........##.#############################.##.....",
	"............##############...........##############################.........",
	"............###########.............###.#.##...###################..........",
	"............##########..............#.......###################....#........",
	".............########...............######....##################.#..........",
	"..............####.................#############..#############.............",
	"...............###..#..............###############...#########..............",
	".................##...............############.###...###..##................",
	"...................#...............#############......#...###..#............",
	"......................####..........############................#...........",
	".....................######.............########..........##..#.............",
	".....................########...........#######..............##...#.........",
	".....................#########..........#######.....................#.......",
	"......................########..........######...................##.........",
	".......................#######...........#####.#................#####.......",
	".......................######............#####.#..............########......",
	".......................#####.............####.................########......",
	".......................####...............##..................###.####......",
	".......................##...........................................#.......",
	"......................##....................................................",
	"......................##....................................................",
	".......................#....................................................",
	"............................................................................",
	"............................................................................",
	".....................####.......................................####........",
	"###............#############################################################",
	"############################################################################",
	"############################################################################",
	"############################################################################"
};

/**
 * @brief Map latitude/longitude to pixel coordinates (0..MAP_H-1, 0..MAP_W-1).
 * @param lat Latitude in degrees (-90..+90).
 * @param lon Longitude in degrees (-180..+180).
 * @param row Output pixel row index.
 * @param col Output pixel column index.
 */
static void latlon_to_px(double lat, double lon, int *row, int *col)
{
	int r = (int)floor((90.0 - lat) * (double)MAP_H / 180.0);
	int c = (int)floor((lon + 180.0) * (double)MAP_W / 360.0);

	if (r < 0)
		r = 0;
	if (r >= MAP_H)
		r = MAP_H - 1;
	if (c < 0)
		c = 0;
	if (c >= MAP_W)
		c = MAP_W - 1;
	*row = r;
	*col = c;
}

/**
 * @brief Compute solar elevation in degrees at a map pixel.
 * @param pr Pixel row (0..MAP_H-1).
 * @param pc Pixel column (0..MAP_W-1).
 * @param sub_lat_rad Subsolar latitude in radians.
 * @param sub_lon_rad Subsolar longitude in radians.
 * @return Solar elevation in degrees (-90..+90).
 */
static double pixel_solar_el(int pr, int pc,
			     double sub_lat_rad, double sub_lon_rad)
{
	double lat = 90.0 - ((double)pr + 0.5) * (180.0 / (double)MAP_H);
	double lon = -180.0 + ((double)pc + 0.5) * (360.0 / (double)MAP_W);
	double lat_rad = lat * DEG_TO_RAD;
	double sin_el = sin(lat_rad) * sin(sub_lat_rad) +
			cos(lat_rad) * cos(sub_lat_rad) *
			cos((lon * DEG_TO_RAD) - sub_lon_rad);

	if (sin_el > 1.0)
		sin_el = 1.0;
	if (sin_el < -1.0)
		sin_el = -1.0;
	return asin(sin_el) * RAD_TO_DEG;
}

/**
 * @brief Select ANSI 256-color index for a land or ocean pixel given solar elevation.
 * @param is_land Non-zero for land, 0 for ocean.
 * @param el_deg Solar elevation in degrees.
 * @return ANSI 256-color palette code.
 */
static int pixel_color_256(int is_land, double el_deg)
{
	if (el_deg >= 0.0)
		return is_land ? 71 : 25;   /* Day: lush green / deep sky blue */
	if (el_deg >= -0.833)
		return is_land ? 179 : 67;  /* Horizon: warm gold / steel blue */
	if (el_deg >= -6.0)
		return is_land ? 172 : 60;  /* Civil twilight: amber / twilight slate */
	if (el_deg >= -12.0)
		return is_land ? 95 : 24;   /* Nautical twilight: dusk rose / deep teal */
	return is_land ? 237 : 17;          /* Night: dark slate / midnight navy */
}

/**
 * @brief Mark great-circle short-path cells on the terminal-row grid.
 * @param lat1 Origin latitude (deg).
 * @param lon1 Origin longitude (deg).
 * @param lat2 Target latitude (deg).
 * @param lon2 Target longitude (deg).
 * @param path_grid Output boolean grid [MAP_ROWS][MAP_W].
 */
static void mark_dx_path(double lat1, double lon1, double lat2, double lon2,
			 unsigned char path_grid[MAP_ROWS][MAP_W])
{
	double p1 = lat1 * DEG_TO_RAD, l1 = lon1 * DEG_TO_RAD;
	double p2 = lat2 * DEG_TO_RAD, l2 = lon2 * DEG_TO_RAD;
	double x1 = cos(p1) * cos(l1), y1 = cos(p1) * sin(l1), z1 = sin(p1);
	double x2 = cos(p2) * cos(l2), y2 = cos(p2) * sin(l2), z2 = sin(p2);
	double dot = x1 * x2 + y1 * y2 + z1 * z2;
	double omega, sin_o;
	int i;

	if (dot > 1.0)
		dot = 1.0;
	if (dot < -1.0)
		dot = -1.0;
	/* Skip coincident or antipodal endpoints where the short path is degenerate */
	omega = acos(dot);
	sin_o = sin(omega);
	if (sin_o < 1e-6)
		return;

	/* Spherical linear interpolation (slerp) along the unit-sphere great circle */
	for (i = 1; i < 128; i++) {
		double f = (double)i / 128.0;
		double a = sin((1.0 - f) * omega) / sin_o;
		double b = sin(f * omega) / sin_o;
		double x = a * x1 + b * x2;
		double y = a * y1 + b * y2;
		double z = a * z1 + b * z2;
		double lat = atan2(z, sqrt(x * x + y * y)) * RAD_TO_DEG;
		double lon = atan2(y, x) * RAD_TO_DEG;
		int pr, pc;

		latlon_to_px(lat, lon, &pr, &pc);
		path_grid[pr / 2][pc] = 1;
	}
}

/**
 * @brief Return left-margin latitude label for a terminal map row (0..MAP_ROWS-1).
 * @param tr Terminal row index.
 * @return 4-character latitude label string.
 */
static const char *row_lat_label(int tr)
{
	/* 18 terminal rows span +90..-90 deg (10 deg/row): 60N/30N/0/30S/60S */
	switch (tr) {
	case 3:
		return "60\xc2\xb0N";
	case 6:
		return "30\xc2\xb0N";
	case 9:
		return "  0\xc2\xb0";
	case 12:
		return "30\xc2\xb0S";
	case 15:
		return "60\xc2\xb0S";
	default:
		return "    ";
	}
}

/**
 * @brief Render an ASCII/Unicode world greyline & solar terminator map.
 * @param opts Parsed CLI options.
 * @param utc_epoch Target UTC epoch timestamp.
 * @param local_dt Target local wall-clock datetime.
 * @return 0 on success.
 */
int render_world_map(const struct cli_opts *opts, int64_t utc_epoch,
		     const struct sunriset_datetime *local_dt)
{
	struct sunriset_sky_pos sun_pos, moon_pos;
	struct sunriset_datetime utc_dt;
	unsigned char path_grid[MAP_ROWS][MAP_W];
	/* Honor standard FORCE_COLOR env var (non-empty and != "0") for pipes/watch */
	const char *fc = getenv("FORCE_COLOR");
	int use_color = opts->force_color ||
			(!opts->no_color &&
			 (isatty(STDOUT_FILENO) || (fc && fc[0] != '\0' && fc[0] != '0')));
	int sun_r, sun_c, moon_r, moon_c, qth_r, qth_c;
	int dx_r = -1, dx_c = -1;
	double sub_lat_rad, sub_lon_rad;
	int tr, c;

	memset(path_grid, 0, sizeof(path_grid));
	sunriset_solar_position(utc_epoch, opts->lat, opts->lon, &sun_pos);
	sunriset_moon_position(utc_epoch, opts->lat, opts->lon, &moon_pos);
	sunriset_epoch_to_datetime(utc_epoch, &utc_dt);

	sub_lat_rad = sun_pos.subpoint_lat * DEG_TO_RAD;
	sub_lon_rad = sun_pos.subpoint_lon * DEG_TO_RAD;

	latlon_to_px(sun_pos.subpoint_lat, sun_pos.subpoint_lon,
		     &sun_r, &sun_c);
	latlon_to_px(moon_pos.subpoint_lat, moon_pos.subpoint_lon,
		     &moon_r, &moon_c);
	latlon_to_px(opts->lat, opts->lon, &qth_r, &qth_c);

	/* Convert pixel rows to terminal rows for symbol placement */
	sun_r /= 2;
	moon_r /= 2;
	qth_r /= 2;

	if (opts->has_dx) {
		latlon_to_px(opts->dx_lat, opts->dx_lon, &dx_r, &dx_c);
		dx_r /= 2;
		mark_dx_path(opts->lat, opts->lon, opts->dx_lat, opts->dx_lon,
			     path_grid);
	}

	if (!opts->no_header) {
		printf("     World Greyline Map  %04d-%02d-%02d %02d:%02d:%02d UTC"
		       "  (Local %02d:%02d)\n",
		       utc_dt.year, utc_dt.month, utc_dt.day,
		       utc_dt.hour, utc_dt.min, utc_dt.sec,
		       local_dt->hour, local_dt->min);
		printf("     QTH %s (%.2f%c,%.2f%c)  "
		       "\xe2\x98\x89 %.1f%c,%.1f%c  \xe2\x98\xbe %.1f%c,%.1f%c",
		       opts->grid,
		       fabs(opts->lat), opts->lat >= 0 ? 'N' : 'S',
		       fabs(opts->lon), opts->lon >= 0 ? 'E' : 'W',
		       fabs(sun_pos.subpoint_lat),
		       sun_pos.subpoint_lat >= 0 ? 'N' : 'S',
		       fabs(sun_pos.subpoint_lon),
		       sun_pos.subpoint_lon >= 0 ? 'E' : 'W',
		       fabs(moon_pos.subpoint_lat),
		       moon_pos.subpoint_lat >= 0 ? 'N' : 'S',
		       fabs(moon_pos.subpoint_lon),
		       moon_pos.subpoint_lon >= 0 ? 'E' : 'W');
		if (opts->has_dx) {
			struct sunriset_path path;

			sunriset_geodesic(opts->lat, opts->lon,
					  opts->dx_lat, opts->dx_lon, &path);
			printf("  DX %s (%.0f km, SP %.0f\xc2\xb0)",
			       opts->dx_grid, path.distance_km,
			       path.bearing_short_deg);
		}
		putchar('\n');
	}

	/* Top rounded Unicode border */
	fputs("     \xe2\x95\xad", stdout); /* ╭ */
	for (c = 0; c < MAP_W; c++)
		fputs("\xe2\x94\x80", stdout); /* ─ */
	fputs("\xe2\x95\xae\n", stdout); /* ╮ */

	for (tr = 0; tr < MAP_ROWS; tr++) {
		int pr_top = tr * 2;
		int pr_bot = pr_top + 1;

		printf("%s \xe2\x94\x82", row_lat_label(tr)); /* │ */

		for (c = 0; c < MAP_W; c++) {
			int land_top = (world_mask[pr_top][c] == '#');
			int land_bot = (world_mask[pr_bot][c] == '#');
			double el_top = pixel_solar_el(pr_top, c,
						       sub_lat_rad, sub_lon_rad);
			double el_bot = pixel_solar_el(pr_bot, c,
						       sub_lat_rad, sub_lon_rad);
			const char *sym = NULL;
			int sym_fg = 15;

			if (tr == qth_r && c == qth_c) {
				sym = "\xe2\x98\x85"; /* ★ */
				sym_fg = 196;
			} else if (opts->has_dx && tr == dx_r && c == dx_c) {
				sym = "\xe2\x97\x86"; /* ◆ */
				sym_fg = 51;
			} else if (tr == sun_r && c == sun_c) {
				sym = "\xe2\x98\x89"; /* ☉ */
				sym_fg = 226;
			} else if (tr == moon_r && c == moon_c) {
				sym = "\xe2\x98\xbe"; /* ☾ */
				sym_fg = 255;
			} else if (path_grid[tr][c]) {
				sym = "\xc2\xb7"; /* · */
				sym_fg = 87;
			}

			if (use_color) {
				/*
				 * Pack two vertical pixels per cell via upper half-block
				 * (U+2580): fg paints top pixel, bg paints bottom pixel.
				 * Marker glyphs reuse bg so they stay legible over the map.
				 */
				int fg = pixel_color_256(land_top, el_top);
				int bg = pixel_color_256(land_bot, el_bot);

				if (sym) {
					printf("\033[1;38;5;%d;48;5;%dm%s\033[0m",
					       sym_fg, bg, sym);
				} else {
					printf("\033[38;5;%d;48;5;%dm\xe2\x96\x80\033[0m",
					       fg, bg); /* ▀ */
				}
			} else {
				if (sym) {
					fputs(sym, stdout);
				} else {
					double el_avg = 0.5 * (el_top + el_bot);

					if (el_avg >= -0.833) {
						/* Daylight half-block continents */
						if (land_top && land_bot)
							fputs("\xe2\x96\x88", stdout); /* █ */
						else if (land_top)
							fputs("\xe2\x96\x80", stdout); /* ▀ */
						else if (land_bot)
							fputs("\xe2\x96\x84", stdout); /* ▄ */
						else
							putchar(' ');
					} else if (el_avg >= -12.0) {
						/* Greyline / twilight */
						if (land_top || land_bot)
							fputs("\xe2\x96\x93", stdout); /* ▓ */
						else
							fputs("\xe2\x96\x91", stdout); /* ░ */
					} else {
						/* Night */
						if (land_top || land_bot)
							fputs("\xe2\x96\x92", stdout); /* ▒ */
						else
							putchar(' ');
					}
				}
			}
		}

		fputs("\xe2\x94\x82\n", stdout); /* │ */
	}

	/* Bottom rounded Unicode border */
	fputs("     \xe2\x95\xb0", stdout); /* ╰ */
	for (c = 0; c < MAP_W; c++)
		fputs("\xe2\x94\x80", stdout); /* ─ */
	fputs("\xe2\x95\xaf\n", stdout); /* ╯ */

	/* Longitude scale aligned to 76 columns */
	printf("     180\xc2\xb0        120\xc2\xb0W        60\xc2\xb0W"
	       "         0\xc2\xb0         60\xc2\xb0" "E        120\xc2\xb0" "E       180\xc2\xb0\n");

	if (!opts->no_header) {
		if (use_color) {
			printf("     \033[38;5;71m\xe2\x96\x88\033[0m Day  "
			       "\033[38;5;172m\xe2\x96\x88\033[0m Civil  "
			       "\033[38;5;95m\xe2\x96\x88\033[0m Nautical  "
			       "\033[38;5;237m\xe2\x96\x88\033[0m Night  "
			       "\033[1;38;5;226m\xe2\x98\x89\033[0m Sun  "
			       "\033[1;38;5;255m\xe2\x98\xbe\033[0m Moon  "
			       "\033[1;38;5;196m\xe2\x98\x85\033[0m QTH");
			if (opts->has_dx)
				printf("  \033[1;38;5;51m\xe2\x97\x86\033[0m DX  "
				       "\033[1;38;5;87m\xc2\xb7\033[0m Path");
			putchar('\n');
		} else {
			printf("     \xe2\x96\x88 Day  \xe2\x96\x93 Greyline  "
			       "\xe2\x96\x92 Night  \xe2\x98\x89 Sun  "
			       "\xe2\x98\xbe Moon  \xe2\x98\x85 QTH");
			if (opts->has_dx)
				printf("  \xe2\x97\x86 DX  \xc2\xb7 Path");
			putchar('\n');
		}
	}

	return 0;
}
