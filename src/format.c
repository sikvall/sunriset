/* SPDX-License-Identifier: MIT */
/**
 * @file format.c
 * @brief Table, CSV, and JSON output formatters for sunriset CLI.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cli.h"

/**
 * @brief Return 8-point compass direction label for an azimuth in degrees.
 * @param az Azimuth in degrees (0..360).
 * @return Static 1- or 2-character compass string.
 */
static const char *compass_dir(double az)
{
	static const char *const dirs[8] = {
		"N", "NE", "E", "SE", "S", "SW", "W", "NW"
	};
	int idx = (int)llround(az / 45.0) % 8;

	if (idx < 0)
		idx += 8;
	return dirs[idx];
}

/**
 * @brief Return the lowercase name of a solar event preset.
 * @param ev Event enum value.
 * @return Static event name string.
 */
static const char *event_name(enum sunriset_event ev)
{
	switch (ev) {
	case SUNRISET_EVENT_OFFICIAL:
		return "official";
	case SUNRISET_EVENT_CIVIL:
		return "civil";
	case SUNRISET_EVENT_NAUTICAL:
		return "nautical";
	case SUNRISET_EVENT_ASTRONOMICAL:
		return "astronomical";
	case SUNRISET_EVENT_CUSTOM:
		return "custom";
	default:
		return "official";
	}
}

/**
 * @brief Return the machine-readable status string (CSV/JSON).
 * @param st Horizon status enum value.
 * @return Static status string ("normal", "polar_day", or "polar_night").
 */
static const char *status_str(enum sunriset_status st)
{
	switch (st) {
	case SUNRISET_STATUS_POLAR_DAY:
		return "polar_day";
	case SUNRISET_STATUS_POLAR_NIGHT:
		return "polar_night";
	default:
		return "normal";
	}
}

/**
 * @brief Return the human-readable status label for table output.
 * @param st Horizon status enum value.
 * @return Static label string (empty for normal days).
 */
static const char *status_human(enum sunriset_status st)
{
	switch (st) {
	case SUNRISET_STATUS_POLAR_DAY:
		return "Polar day";
	case SUNRISET_STATUS_POLAR_NIGHT:
		return "Polar night";
	default:
		return "";
	}
}

/**
 * @brief Format a sunriset_time into HH:MM or HH:MM:SS with optional +-1d suffix.
 * @param t Time structure to format.
 * @param show_sec Non-zero to include seconds.
 * @param is_table Non-zero for table output ("--:--" when invalid), 0 for CSV/JSON.
 * @param buf Destination buffer.
 * @param sz Buffer size in bytes.
 */
static void fmt_time(const struct sunriset_time *t, int show_sec,
		     int is_table, char *buf, size_t sz)
{
	int h, m, s, day_off;

	if (!t->valid) {
		if (is_table)
			snprintf(buf, sz, "%s", show_sec ? "--:--:--" : "--:--");
		else
			buf[0] = '\0';
		return;
	}

	day_off = t->day_offset;
	h = t->hour;
	m = t->min;
	s = t->sec;

	if (!show_sec) {
		/* Round to nearest minute, carrying 23:59:30+ into +1d 00:00 */
		if (s >= 30) {
			m++;
			if (m >= 60) {
				m = 0;
				h++;
				if (h >= 24) {
					h = 0;
					day_off++;
				}
			}
		}
		if (day_off != 0)
			snprintf(buf, sz, "%02d:%02d%+dd", h, m, day_off);
		else
			snprintf(buf, sz, "%02d:%02d", h, m);
	} else {
		if (day_off != 0)
			snprintf(buf, sz, "%02d:%02d:%02d%+dd",
				 h, m, s, day_off);
		else
			snprintf(buf, sz, "%02d:%02d:%02d", h, m, s);
	}
}

/**
 * @brief Format daylight and night durations guaranteeing Daylight + Night == 24h.
 * @param daylight_sec Daylight duration in seconds.
 * @param show_sec Non-zero for HH:MM:SS precision.
 * @param day_buf Output buffer for daylight duration.
 * @param day_sz Size of @p day_buf.
 * @param night_buf Output buffer for night duration.
 * @param night_sz Size of @p night_buf.
 */
static void fmt_durations(double daylight_sec, int show_sec,
			  char *day_buf, size_t day_sz,
			  char *night_buf, size_t night_sz)
{
	if (!show_sec) {
		int dmin = (int)llround(daylight_sec / 60.0);
		int nmin;

		if (dmin < 0)
			dmin = 0;
		if (dmin > 1440)
			dmin = 1440;
		/* Derive night from rounded daylight so Daylight + Night always equals 24:00 */
		nmin = 1440 - dmin;
		snprintf(day_buf, day_sz, "%02d:%02d", dmin / 60, dmin % 60);
		snprintf(night_buf, night_sz, "%02d:%02d", nmin / 60, nmin % 60);
	} else {
		int dsec = (int)llround(daylight_sec);
		int nsec;

		if (dsec < 0)
			dsec = 0;
		if (dsec > 86400)
			dsec = 86400;
		nsec = 86400 - dsec;
		snprintf(day_buf, day_sz, "%02d:%02d:%02d",
			 dsec / 3600, (dsec % 3600) / 60, dsec % 60);
		snprintf(night_buf, night_sz, "%02d:%02d:%02d",
			 nsec / 3600, (nsec % 3600) / 60, nsec % 60);
	}
}

/**
 * @brief Format the active timezone label for headers and JSON metadata.
 * @param opts Parsed CLI options.
 * @param buf Destination buffer.
 * @param sz Buffer size in bytes.
 */
static void fmt_tz_label(const struct cli_opts *opts, char *buf, size_t sz)
{
	int off = opts->tz_offset_sec;
	char sign = (off < 0) ? '-' : '+';
	int abs_off = (off < 0) ? -off : off;

	if (opts->tz_mode == TZ_MODE_UTC)
		snprintf(buf, sz, "UTC");
	else if (opts->tz_mode == TZ_MODE_LOCAL)
		snprintf(buf, sz, "local");
	else
		snprintf(buf, sz, "UTC%c%02d:%02d",
			 sign, abs_off / 3600, (abs_off % 3600) / 60);
}

/**
 * @brief Return the table column header label for a given column and event type.
 * @param col Column identifier.
 * @param ev Active solar event (switches Sunrise/Sunset to Dawn/Dusk for twilight).
 * @return Static column header string.
 */
static const char *col_header_table(enum cli_col col, enum sunriset_event ev)
{
	int is_twilight = (ev == SUNRISET_EVENT_CIVIL ||
			   ev == SUNRISET_EVENT_NAUTICAL ||
			   ev == SUNRISET_EVENT_ASTRONOMICAL);

	switch (col) {
	case COL_DATE:
		return "Date";
	case COL_SUNRISE:
		return is_twilight ? "Dawn" : "Sunrise";
	case COL_SUNSET:
		return is_twilight ? "Dusk" : "Sunset";
	case COL_NOON:
		return "Noon";
	case COL_DAYLIGHT:
		return "Daylight";
	case COL_NIGHT:
		return "Night";
	case COL_MOONRISE:
		return "Moonrise";
	case COL_MOONSET:
		return "Moonset";
	case COL_MOON:
		return "Moon";
	case COL_SUNRISE_AZ:
		return is_twilight ? "Dawn Az" : "Rise Az";
	case COL_SUNSET_AZ:
		return is_twilight ? "Dusk Az" : "Set Az";
	case COL_NOON_EL:
		return "Noon El";
	case COL_DELTA:
		return "Delta";
	case COL_BAR:
		return "00    06    12    18  24";
	case COL_STATUS:
		return "Status";
	default:
		return "";
	}
}

/**
 * @brief Return the machine-readable CSV/JSON key name for a column.
 * @param col Column identifier.
 * @return Static lowercase key name.
 */
static const char *col_key_machine(enum cli_col col)
{
	switch (col) {
	case COL_DATE:
		return "date";
	case COL_SUNRISE:
		return "sunrise";
	case COL_SUNSET:
		return "sunset";
	case COL_NOON:
		return "noon";
	case COL_DAYLIGHT:
		return "daylight";
	case COL_NIGHT:
		return "night";
	case COL_MOONRISE:
		return "moonrise";
	case COL_MOONSET:
		return "moonset";
	case COL_MOON:
		return "moon";
	case COL_SUNRISE_AZ:
		return "sunrise_az";
	case COL_SUNSET_AZ:
		return "sunset_az";
	case COL_NOON_EL:
		return "noon_el";
	case COL_DELTA:
		return "delta";
	case COL_BAR:
		return "bar";
	case COL_STATUS:
		return "status";
	default:
		return "";
	}
}

/**
 * @brief Return the fixed display width of a column in table mode.
 * @param col Column identifier.
 * @param show_sec Non-zero if seconds precision is enabled.
 * @return Column width in characters.
 */
static int col_width_table(enum cli_col col, int show_sec, int moon_icons)
{
	int tw = show_sec ? 11 : 8;

	switch (col) {
	case COL_DATE:
		return 10;
	case COL_SUNRISE:
	case COL_SUNSET:
	case COL_NOON:
	case COL_MOONRISE:
	case COL_MOONSET:
		return tw;
	case COL_DAYLIGHT:
	case COL_NIGHT:
		return 8;
	case COL_MOON:
		return moon_icons ? 11 : 8;
	case COL_SUNRISE_AZ:
	case COL_SUNSET_AZ:
		return 8;
	case COL_NOON_EL:
		return 7;
	case COL_DELTA:
		return show_sec ? 9 : 7;
	case COL_BAR:
		return 24;
	case COL_STATUS:
		return 11;
	default:
		return 8;
	}
}

/**
 * @brief Format a 24-hour Unicode daylight/twilight timeline bar.
 * @param row Daily calculation row.
 * @param buf Destination buffer (must be >= 96 bytes for UTF-8).
 * @param sz Buffer size.
 */
static void fmt_daylight_bar(const struct cli_day_row *row,
			     char *buf, size_t sz)
{
	size_t pos = 0;
	int h;
	int noon_h = row->solar.noon.valid ? row->solar.noon.hour : -1;

	buf[0] = '\0';
	for (h = 0; h < 24; h++) {
		/* Sample the midpoint (HH:30) of each 1-hour timeline bin */
		double mid_sec = ((double)h + 0.5) * 3600.0;
		const char *ch = "\xe2\x96\x91"; /* ░ night */

		if (row->solar.status == SUNRISET_STATUS_POLAR_DAY) {
			ch = "\xe2\x96\x88"; /* █ daylight */
		} else if (row->solar.status == SUNRISET_STATUS_POLAR_NIGHT) {
			if (row->has_civil &&
			    row->civil.status == SUNRISET_STATUS_POLAR_DAY)
				ch = "\xe2\x96\x92"; /* ▒ twilight */
			else if (row->has_civil &&
				 row->civil.status == SUNRISET_STATUS_NORMAL &&
				 mid_sec >= row->civil.sunrise.local_sec &&
				 mid_sec <= row->civil.sunset.local_sec)
				ch = "\xe2\x96\x92";
		} else {
			if (mid_sec >= row->solar.sunrise.local_sec &&
			    mid_sec <= row->solar.sunset.local_sec) {
				ch = "\xe2\x96\x88"; /* █ daylight */
			} else if (row->has_civil) {
				if (row->civil.status == SUNRISET_STATUS_POLAR_DAY ||
				    (row->civil.status == SUNRISET_STATUS_NORMAL &&
				     mid_sec >= row->civil.sunrise.local_sec &&
				     mid_sec <= row->civil.sunset.local_sec))
					ch = "\xe2\x96\x92"; /* ▒ twilight */
			}
		}

		if (h == noon_h &&
		    row->solar.status != SUNRISET_STATUS_POLAR_NIGHT)
			ch = "\xe2\x94\x82"; /* │ solar noon */

		if (pos + strlen(ch) + 1 < sz) {
			memcpy(buf + pos, ch, strlen(ch));
			pos += strlen(ch);
		}
	}
	buf[pos] = '\0';
}

/**
 * @brief Format a signed daylight delta vs previous day.
 * @param delta_sec Difference in seconds (today - yesterday).
 * @param show_sec Non-zero for +-HH:MM:SS, 0 for +-MM:SS.
 * @param buf Destination buffer.
 * @param sz Buffer size.
 */
static void fmt_delta(double delta_sec, int show_sec, char *buf, size_t sz)
{
	int d = (int)llround(delta_sec);
	char sign = (d < 0) ? '-' : '+';
	int ad = (d < 0) ? -d : d;

	if (show_sec || ad >= 3600)
		snprintf(buf, sz, "%c%02d:%02d:%02d",
			 sign, ad / 3600, (ad % 3600) / 60, ad % 60);
	else
		snprintf(buf, sz, "%c%02d:%02d", sign, ad / 60, ad % 60);
}

/**
 * @brief Format a single cell value for table or CSV/JSON output.
 * @param opts Parsed CLI options.
 * @param row Daily calculation row.
 * @param col Column to format.
 * @param is_table Non-zero for table formatting, 0 for CSV/JSON.
 * @param buf Destination buffer.
 * @param sz Buffer size in bytes.
 */
static void fmt_cell(const struct cli_opts *opts,
		     const struct cli_day_row *row, enum cli_col col,
		     int is_table, char *buf, size_t sz)
{
	char d_buf[16], n_buf[16];
	int show_sec = opts->show_seconds;

	switch (col) {
	case COL_DATE:
		snprintf(buf, sz, "%04d-%02d-%02d",
			 row->solar.date.year, row->solar.date.month,
			 row->solar.date.day);
		break;
	case COL_SUNRISE:
		fmt_time(&row->solar.sunrise, show_sec, is_table, buf, sz);
		break;
	case COL_SUNSET:
		fmt_time(&row->solar.sunset, show_sec, is_table, buf, sz);
		break;
	case COL_NOON:
		fmt_time(&row->solar.noon, show_sec, is_table, buf, sz);
		break;
	case COL_DAYLIGHT:
		fmt_durations(row->solar.daylight_sec, show_sec,
			      d_buf, sizeof(d_buf), n_buf, sizeof(n_buf));
		snprintf(buf, sz, "%s", d_buf);
		break;
	case COL_NIGHT:
		fmt_durations(row->solar.daylight_sec, show_sec,
			      d_buf, sizeof(d_buf), n_buf, sizeof(n_buf));
		snprintf(buf, sz, "%s", n_buf);
		break;
	case COL_MOONRISE:
		if (row->has_moon)
			fmt_time(&row->moon.moonrise, show_sec, is_table,
				 buf, sz);
		else
			buf[0] = '\0';
		break;
	case COL_MOONSET:
		if (row->has_moon)
			fmt_time(&row->moon.moonset, show_sec, is_table,
				 buf, sz);
		else
			buf[0] = '\0';
		break;
	case COL_MOON:
		if (row->has_moon) {
			int pct = (int)llround(row->moon.illumination_pct);

			if (is_table && opts->moon_icons)
				snprintf(buf, sz, "%s %3d%% Q%d",
					 sunriset_moon_phase_icon(row->moon.phase),
					 pct, row->moon.quarter);
			else if (is_table)
				snprintf(buf, sz, "%3d%% Q%d", pct,
					 row->moon.quarter);
			else
				snprintf(buf, sz, "%d%% Q%d", pct,
					 row->moon.quarter);
		} else {
			buf[0] = '\0';
		}
		break;
	case COL_SUNRISE_AZ:
		if (row->solar.status == SUNRISET_STATUS_NORMAL) {
			if (is_table)
				snprintf(buf, sz, "%3.0f\xc2\xb0 %-2s",
					 row->solar.sunrise_az_deg,
					 compass_dir(row->solar.sunrise_az_deg));
			else
				snprintf(buf, sz, "%.1f",
					 row->solar.sunrise_az_deg);
		} else {
			snprintf(buf, sz, "%s", is_table ? "---" : "");
		}
		break;
	case COL_SUNSET_AZ:
		if (row->solar.status == SUNRISET_STATUS_NORMAL) {
			if (is_table)
				snprintf(buf, sz, "%3.0f\xc2\xb0 %-2s",
					 row->solar.sunset_az_deg,
					 compass_dir(row->solar.sunset_az_deg));
			else
				snprintf(buf, sz, "%.1f",
					 row->solar.sunset_az_deg);
		} else {
			snprintf(buf, sz, "%s", is_table ? "---" : "");
		}
		break;
	case COL_NOON_EL:
		if (is_table)
			snprintf(buf, sz, "%5.1f\xc2\xb0",
				 row->solar.noon_el_deg);
		else
			snprintf(buf, sz, "%.1f", row->solar.noon_el_deg);
		break;
	case COL_DELTA:
		if (row->has_prev_daylight)
			fmt_delta(row->solar.daylight_sec -
				  row->prev_daylight_sec,
				  show_sec, buf, sz);
		else
			snprintf(buf, sz, "%s", is_table ? "---" : "");
		break;
	case COL_BAR:
		fmt_daylight_bar(row, buf, sz);
		break;
	case COL_STATUS:
		snprintf(buf, sz, "%s",
			 is_table ? status_human(row->solar.status) :
				    status_str(row->solar.status));
		break;
	}
}

/**
 * @brief Return the English month name for a month number (1..12).
 * @param month Month number (1..12).
 * @return Static month name string.
 */
static const char *month_name(int month)
{
	static const char *const names[12] = {
		"January", "February", "March", "April", "May", "June",
		"July", "August", "September", "October", "November",
		"December"
	};

	if (month < 1 || month > 12)
		return "";
	return names[month - 1];
}

/**
 * @brief Print the table column header row and dashed separator line.
 * @param opts Parsed CLI options.
 */
static void print_table_col_headers(const struct cli_opts *opts)
{
	int c;

	for (c = 0; c < opts->num_cols; c++) {
		int w = col_width_table(opts->cols[c], opts->show_seconds,
					opts->moon_icons);

		printf("%-*s%s", w,
		       col_header_table(opts->cols[c], opts->event),
		       (c + 1 < opts->num_cols) ? "  " : "\n");
	}
	for (c = 0; c < opts->num_cols; c++) {
		int w = col_width_table(opts->cols[c], opts->show_seconds,
					opts->moon_icons);
		int k;

		for (k = 0; k < w; k++)
			putchar('-');
		printf("%s", (c + 1 < opts->num_cols) ? "  " : "\n");
	}
}

/**
 * @brief Compute visual column width of a UTF-8 cell string.
 * @param s UTF-8 string.
 * @return Display width in terminal columns.
 */
static int utf8_display_width(const char *s)
{
	int w = 0;
	const unsigned char *p = (const unsigned char *)s;

	while (*p) {
		if (*p < 0x80) {
			w += 1;
			p += 1;
		} else if ((*p & 0xE0) == 0xC0) {
			/* 2-byte UTF-8 (e.g. degree sign U+00B0) */
			w += 1;
			p += 2;
		} else if ((*p & 0xF0) == 0xE0) {
			/* 3-byte UTF-8 (e.g. box/block drawing chars) */
			w += 1;
			p += 3;
		} else if ((*p & 0xF8) == 0xF0) {
			/* 4-byte UTF-8 (e.g. Moon emoji U+1F311..1F318) */
			w += 2;
			p += 4;
		} else {
			p += 1;
		}
	}
	return w;
}

/**
 * @brief Print a UTF-8 cell padded with spaces to visual width @p w.
 * @param s Cell string.
 * @param w Target display width.
 */
static void print_padded_cell(const char *s, int w)
{
	int vw = utf8_display_width(s);
	int pad = w - vw;

	fputs(s, stdout);
	while (pad-- > 0)
		putchar(' ');
}

/**
 * @brief Render rows, seasonal events, and lunar phases as an aligned text table.
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 * @param seasons Solstice/equinox events within the range.
 * @param nseasons Number of seasonal events.
 * @param moon_phases Major lunar phase events within the range.
 * @param nmoon_phases Number of lunar phase events.
 */
static void print_table(const struct cli_opts *opts,
			const struct cli_day_row *rows, size_t nrows,
			const struct sunriset_season_event *seasons,
			size_t nseasons,
			const struct sunriset_moon_phase_event *moon_phases,
			size_t nmoon_phases)
{
	char tz_buf[32];
	size_t r;
	int c;
	int has_status_col = 0;
	int multi_month = 0;

	for (c = 0; c < opts->num_cols; c++) {
		if (opts->cols[c] == COL_STATUS)
			has_status_col = 1;
	}
	for (r = 1; r < nrows; r++) {
		if (rows[r].solar.date.month != rows[r - 1].solar.date.month ||
		    rows[r].solar.date.year != rows[r - 1].solar.date.year) {
			multi_month = 1;
			break;
		}
	}

	if (!opts->no_header) {
		fmt_tz_label(opts, tz_buf, sizeof(tz_buf));
		printf("Location: %.4f%c, %.4f%c (%s)  TZ: %s",
		       fabs(opts->lat), opts->lat >= 0 ? 'N' : 'S',
		       fabs(opts->lon), opts->lon >= 0 ? 'E' : 'W',
		       opts->grid, tz_buf);
		if (opts->eu_dst)
			printf(" (EU DST +01:00)");
		else if (opts->us_dst)
			printf(" (US DST +01:00)");
		else if (opts->dst.enabled)
			printf(" (DST +%02d:%02d)",
			       opts->dst.offset_sec / 3600,
			       (opts->dst.offset_sec % 3600) / 60);
		if (opts->height_m > 0.0)
			printf("  Height: %.1fm", opts->height_m);
		if (opts->screening_height_m > 0.0)
			printf("  Screening: %.1fm", opts->screening_height_m);
		if (opts->event != SUNRISET_EVENT_OFFICIAL ||
		    opts->no_refraction) {
			printf("  Event: %s", event_name(opts->event));
			if (opts->event == SUNRISET_EVENT_CUSTOM)
				printf(" (%.3f deg)", opts->custom_angle_deg);
			if (opts->no_refraction)
				printf(" (no refraction)");
		}
		printf("\n");

		if (!multi_month)
			print_table_col_headers(opts);
	}

	for (r = 0; r < nrows; r++) {
		if (multi_month && !opts->no_header &&
		    (r == 0 ||
		     rows[r].solar.date.month != rows[r - 1].solar.date.month ||
		     rows[r].solar.date.year != rows[r - 1].solar.date.year)) {
			printf("\n%s %04d\n",
			       month_name(rows[r].solar.date.month),
			       rows[r].solar.date.year);
			print_table_col_headers(opts);
		}
		for (c = 0; c < opts->num_cols; c++) {
			char cell[128];
			int w = col_width_table(opts->cols[c],
						opts->show_seconds,
						opts->moon_icons);

			fmt_cell(opts, &rows[r], opts->cols[c],
				 1, cell, sizeof(cell));
			print_padded_cell(cell, w);
			if (c + 1 < opts->num_cols)
				fputs("  ", stdout);
		}
		if (!has_status_col &&
		    rows[r].solar.status != SUNRISET_STATUS_NORMAL)
			printf("  (%s)", status_human(rows[r].solar.status));
		putchar('\n');
	}

	if (nseasons > 0 && !opts->no_header) {
		size_t s;

		printf("\nSolstices & Equinoxes:\n");
		for (s = 0; s < nseasons; s++) {
			const struct sunriset_datetime *dt = &seasons[s].local;

			if (opts->show_seconds) {
				printf("  %04d-%02d-%02d %02d:%02d:%02d  %s\n",
				       dt->year, dt->month, dt->day,
				       dt->hour, dt->min, dt->sec,
				       sunriset_season_name(seasons[s].type));
			} else {
				struct sunriset_datetime rdt = *dt;
				int64_t ep = 0;

				/* Add 30 s before truncating seconds to round to nearest minute with date rollover */
				if (sunriset_datetime_to_epoch(dt, &ep) ==
				    SUNRISET_OK)
					sunriset_epoch_to_datetime(ep + 30,
								   &rdt);
				printf("  %04d-%02d-%02d %02d:%02d  %s\n",
				       rdt.year, rdt.month, rdt.day,
				       rdt.hour, rdt.min,
				       sunriset_season_name(seasons[s].type));
			}
		}
	}

	if (nmoon_phases > 0 && !opts->no_header) {
		size_t m;

		printf("\nMajor Moon Phases:\n");
		for (m = 0; m < nmoon_phases; m++) {
			const struct sunriset_datetime *dt =
				&moon_phases[m].local;
			const char *icon = opts->moon_icons ?
				sunriset_moon_phase_icon(moon_phases[m].phase) :
				"";
			const char *sp = opts->moon_icons ? " " : "";

			if (opts->show_seconds) {
				printf("  %04d-%02d-%02d %02d:%02d:%02d  %s%s%s\n",
				       dt->year, dt->month, dt->day,
				       dt->hour, dt->min, dt->sec,
				       icon, sp,
				       sunriset_moon_phase_name(
					       moon_phases[m].phase));
			} else {
				struct sunriset_datetime rdt = *dt;
				int64_t ep = 0;

				/* Add 30 s before truncating seconds to round to nearest minute with date rollover */
				if (sunriset_datetime_to_epoch(dt, &ep) ==
				    SUNRISET_OK)
					sunriset_epoch_to_datetime(ep + 30,
								   &rdt);
				printf("  %04d-%02d-%02d %02d:%02d  %s%s%s\n",
				       rdt.year, rdt.month, rdt.day,
				       rdt.hour, rdt.min,
				       icon, sp,
				       sunriset_moon_phase_name(
					       moon_phases[m].phase));
			}
		}
	}
}

/**
 * @brief Render rows in CSV format.
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 */
static void print_csv(const struct cli_opts *opts,
		      const struct cli_day_row *rows, size_t nrows)
{
	size_t r;
	int c;

	if (!opts->no_header) {
		for (c = 0; c < opts->num_cols; c++)
			printf("%s%s", col_key_machine(opts->cols[c]),
			       (c + 1 < opts->num_cols) ? "," : "\n");
	}

	for (r = 0; r < nrows; r++) {
		for (c = 0; c < opts->num_cols; c++) {
			char cell[128];

			fmt_cell(opts, &rows[r], opts->cols[c],
				 0, cell, sizeof(cell));
			printf("%s%s", cell,
			       (c + 1 < opts->num_cols) ? "," : "\n");
		}
	}
}

/**
 * @brief Render metadata, seasonal events, lunar phases, and daily rows as JSON.
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 * @param seasons Solstice/equinox events within the range.
 * @param nseasons Number of seasonal events.
 * @param moon_phases Major lunar phase events within the range.
 * @param nmoon_phases Number of lunar phase events.
 */
static void print_json(const struct cli_opts *opts,
		       const struct cli_day_row *rows, size_t nrows,
		       const struct sunriset_season_event *seasons,
		       size_t nseasons,
		       const struct sunriset_moon_phase_event *moon_phases,
		       size_t nmoon_phases)
{
	char tz_buf[32];
	size_t r, s;
	int c;
	double zenith = (nrows > 0) ? rows[0].solar.zenith_deg : 0.0;

	fmt_tz_label(opts, tz_buf, sizeof(tz_buf));
	printf("{\n"
	       "  \"lat\": %.6f,\n"
	       "  \"long\": %.6f,\n"
	       "  \"grid\": \"%s\",\n"
	       "  \"tz\": \"%s\",\n"
	       "  \"height_m\": %.2f,\n"
	       "  \"screening_height_m\": %.2f,\n"
	       "  \"event\": \"%s\",\n"
	       "  \"zenith_deg\": %.4f,\n",
	       opts->lat, opts->lon, opts->grid, tz_buf,
	       opts->height_m, opts->screening_height_m,
	       event_name(opts->event), zenith);

	if (nseasons > 0) {
		printf("  \"seasons\": [\n");
		for (s = 0; s < nseasons; s++) {
			const struct sunriset_datetime *dt = &seasons[s].local;

			printf("    {\"name\": \"%s\", "
			       "\"time\": \"%04d-%02d-%02dT%02d:%02d:%02d\"}%s\n",
			       sunriset_season_name(seasons[s].type),
			       dt->year, dt->month, dt->day,
			       dt->hour, dt->min, dt->sec,
			       (s + 1 < nseasons) ? "," : "");
		}
		printf("  ],\n");
	}

	if (nmoon_phases > 0) {
		printf("  \"moon_phases\": [\n");
		for (s = 0; s < nmoon_phases; s++) {
			const struct sunriset_datetime *dt =
				&moon_phases[s].local;

			printf("    {\"name\": \"%s\", "
			       "\"time\": \"%04d-%02d-%02dT%02d:%02d:%02d\"}%s\n",
			       sunriset_moon_phase_name(moon_phases[s].phase),
			       dt->year, dt->month, dt->day,
			       dt->hour, dt->min, dt->sec,
			       (s + 1 < nmoon_phases) ? "," : "");
		}
		printf("  ],\n");
	}

	printf("  \"days\": [\n");
	for (r = 0; r < nrows; r++) {
		printf("    {");
		for (c = 0; c < opts->num_cols; c++) {
			char cell[128];
			enum cli_col col = opts->cols[c];
			const char *key = col_key_machine(col);

			/* Emit numeric angles unquoted, absent optional events as null, else quoted strings */
			fmt_cell(opts, &rows[r], col, 0, cell, sizeof(cell));
			if (col == COL_MOON && rows[r].has_moon) {
				printf("\"%s\": {\"illumination_pct\": %.1f, "
				       "\"quarter\": %d, \"phase\": \"%s\"}",
				       key, rows[r].moon.illumination_pct,
				       rows[r].moon.quarter,
				       sunriset_moon_phase_name(
					       rows[r].moon.phase));
			} else if ((col == COL_SUNRISE_AZ ||
				    col == COL_SUNSET_AZ ||
				    col == COL_NOON_EL) && cell[0] != '\0') {
				printf("\"%s\": %s", key, cell);
			} else if ((col == COL_SUNRISE || col == COL_SUNSET ||
				    col == COL_MOONRISE || col == COL_MOONSET ||
				    col == COL_SUNRISE_AZ ||
				    col == COL_SUNSET_AZ ||
				    col == COL_DELTA) &&
				   cell[0] == '\0') {
				printf("\"%s\": null", key);
			} else {
				printf("\"%s\": \"%s\"", key, cell);
			}
			if (c + 1 < opts->num_cols)
				printf(", ");
		}
		printf("}%s\n", (r + 1 < nrows) ? "," : "");
	}
	printf("  ]\n}\n");
}

/**
 * @brief Dispatch output rendering to the selected formatter (table, CSV, or JSON).
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 * @param seasons Solstice/equinox events within the range.
 * @param nseasons Number of seasonal events.
 * @param moon_phases Major lunar phase events within the range.
 * @param nmoon_phases Number of lunar phase events.
 * @return 0 on success.
 */
int format_output(const struct cli_opts *opts,
		  const struct cli_day_row *rows, size_t nrows,
		  const struct sunriset_season_event *seasons,
		  size_t nseasons,
		  const struct sunriset_moon_phase_event *moon_phases,
		  size_t nmoon_phases)
{
	switch (opts->format) {
	case FMT_TABLE:
		print_table(opts, rows, nrows, seasons, nseasons,
			    moon_phases, nmoon_phases);
		break;
	case FMT_CSV:
		print_csv(opts, rows, nrows);
		break;
	case FMT_JSON:
		print_json(opts, rows, nrows, seasons, nseasons,
			   moon_phases, nmoon_phases);
		break;
	}
	return 0;
}

/**
 * @brief Classify current sky state from solar elevation angle.
 * @param el_deg Solar elevation in degrees.
 * @return Static sky state description string.
 */
static const char *sky_state_name(double el_deg)
{
	if (el_deg >= -0.833333)
		return "Daylight";
	if (el_deg >= -6.0)
		return "Civil twilight";
	if (el_deg >= -12.0)
		return "Nautical twilight";
	if (el_deg >= -18.0)
		return "Astronomical twilight";
	return "Night";
}

/**
 * @brief Render instantaneous sky snapshot (--now / --at).
 */
int format_snapshot(const struct cli_opts *opts, int64_t utc_epoch,
		    const struct sunriset_datetime *local_dt,
		    const struct sunriset_result *today_solar,
		    double prev_daylight_sec,
		    const struct sunriset_sky_pos *sun_pos,
		    const struct sunriset_sky_pos *moon_pos,
		    const struct sunriset_moon_result *today_moon)
{
	char tz_buf[32], rise_b[24], noon_b[24], set_b[24];
	char day_b[24], night_b[24], delta_b[24];
	char mrise_b[24], mset_b[24];
	struct sunriset_datetime dt0;
	int64_t ep0 = 0;
	const char *next_name = NULL;
	int64_t next_sec = 0;
	const char *state = sky_state_name(sun_pos->elevation_deg);

	fmt_tz_label(opts, tz_buf, sizeof(tz_buf));
	fmt_time(&today_solar->sunrise, opts->show_seconds, 1,
		 rise_b, sizeof(rise_b));
	fmt_time(&today_solar->noon, opts->show_seconds, 1,
		 noon_b, sizeof(noon_b));
	fmt_time(&today_solar->sunset, opts->show_seconds, 1,
		 set_b, sizeof(set_b));
	fmt_durations(today_solar->daylight_sec, opts->show_seconds,
		      day_b, sizeof(day_b), night_b, sizeof(night_b));
	fmt_delta(today_solar->daylight_sec - prev_daylight_sec,
		  opts->show_seconds, delta_b, sizeof(delta_b));
	fmt_time(&today_moon->moonrise, opts->show_seconds, 1,
		 mrise_b, sizeof(mrise_b));
	fmt_time(&today_moon->moonset, opts->show_seconds, 1,
		 mset_b, sizeof(mset_b));

	dt0 = (struct sunriset_datetime){
		today_solar->date.year, today_solar->date.month,
		today_solar->date.day, 0, 0, 0
	};
	sunriset_datetime_to_epoch(&dt0, &ep0);

	if (today_solar->status == SUNRISET_STATUS_NORMAL) {
		int64_t r_ep = ep0 + (int64_t)llround(today_solar->sunrise.utc_sec);
		int64_t n_ep = ep0 + (int64_t)llround(today_solar->noon.utc_sec);
		int64_t s_ep = ep0 + (int64_t)llround(today_solar->sunset.utc_sec);

		if (utc_epoch < r_ep) {
			next_name = "Sunrise";
			next_sec = r_ep - utc_epoch;
		} else if (utc_epoch < n_ep) {
			next_name = "Solar noon";
			next_sec = n_ep - utc_epoch;
		} else if (utc_epoch < s_ep) {
			next_name = "Sunset";
			next_sec = s_ep - utc_epoch;
		}
	}

	if (opts->format == FMT_JSON) {
		printf("{\n"
		       "  \"time_local\": \"%04d-%02d-%02dT%02d:%02d:%02d\",\n"
		       "  \"tz\": \"%s\",\n"
		       "  \"lat\": %.6f,\n"
		       "  \"long\": %.6f,\n"
		       "  \"grid\": \"%s\",\n"
		       "  \"sky_state\": \"%s\",\n"
		       "  \"sun\": {\"azimuth_deg\": %.2f, \"elevation_deg\": %.2f, "
		       "\"compass\": \"%s\", \"subsolar_lat\": %.2f, \"subsolar_lon\": %.2f},\n"
		       "  \"moon\": {\"azimuth_deg\": %.2f, \"elevation_deg\": %.2f, "
		       "\"illumination_pct\": %.1f, \"quarter\": %d, \"phase\": \"%s\"},\n"
		       "  \"today\": {\"sunrise\": \"%s\", \"noon\": \"%s\", "
		       "\"noon_el_deg\": %.1f, \"sunset\": \"%s\", "
		       "\"daylight\": \"%s\", \"delta\": \"%s\"}",
		       local_dt->year, local_dt->month, local_dt->day,
		       local_dt->hour, local_dt->min, local_dt->sec,
		       tz_buf, opts->lat, opts->lon, opts->grid, state,
		       sun_pos->azimuth_deg, sun_pos->elevation_deg,
		       compass_dir(sun_pos->azimuth_deg),
		       sun_pos->subpoint_lat, sun_pos->subpoint_lon,
		       moon_pos->azimuth_deg, moon_pos->elevation_deg,
		       today_moon->illumination_pct, today_moon->quarter,
		       sunriset_moon_phase_name(today_moon->phase),
		       rise_b, noon_b, today_solar->noon_el_deg, set_b,
		       day_b, delta_b);
		if (next_name)
			printf(",\n  \"next_event\": {\"name\": \"%s\", \"in_sec\": %lld}\n",
			       next_name, (long long)next_sec);
		else
			printf("\n");
		printf("}\n");
		return 0;
	}

	printf("Sky Snapshot  %04d-%02d-%02d %02d:%02d:%02d  (%s)\n",
	       local_dt->year, local_dt->month, local_dt->day,
	       local_dt->hour, local_dt->min, local_dt->sec, tz_buf);
	printf("Location:     %.4f%c, %.4f%c (%s)\n",
	       fabs(opts->lat), opts->lat >= 0 ? 'N' : 'S',
	       fabs(opts->lon), opts->lon >= 0 ? 'E' : 'W', opts->grid);
	printf("Sky State:    %s\n", state);
	printf("Sun:          Az %.1f\xc2\xb0 (%s)   El %+.1f\xc2\xb0\n",
	       sun_pos->azimuth_deg, compass_dir(sun_pos->azimuth_deg),
	       sun_pos->elevation_deg);
	if (next_name) {
		int nh = (int)(next_sec / 3600);
		int nm = (int)((next_sec % 3600) / 60);
		int ns = (int)(next_sec % 60);

		if (opts->show_seconds)
			printf("Next Event:   %s in %dh %02dm %02ds\n",
			       next_name, nh, nm, ns);
		else
			printf("Next Event:   %s in %dh %02dm\n",
			       next_name, nh, nm);
	}
	printf("Today:        Rise %s (%.0f\xc2\xb0 %s)  Noon %s (%.1f\xc2\xb0)  Set %s (%.0f\xc2\xb0 %s)\n",
	       rise_b, today_solar->sunrise_az_deg,
	       compass_dir(today_solar->sunrise_az_deg),
	       noon_b, today_solar->noon_el_deg,
	       set_b, today_solar->sunset_az_deg,
	       compass_dir(today_solar->sunset_az_deg));
	printf("Daylight:     %s (%s vs yesterday)   Night: %s\n",
	       day_b, delta_b, night_b);
	printf("Moon:         %s%s%.1f%% Q%d (%s)   Az %.1f\xc2\xb0 (%s)   El %+.1f\xc2\xb0\n",
	       opts->moon_icons ? sunriset_moon_phase_icon(today_moon->phase) : "",
	       opts->moon_icons ? " " : "",
	       today_moon->illumination_pct, today_moon->quarter,
	       sunriset_moon_phase_name(today_moon->phase),
	       moon_pos->azimuth_deg, compass_dir(moon_pos->azimuth_deg),
	       moon_pos->elevation_deg);
	printf("Moon Times:   Rise %s   Set %s\n", mrise_b, mset_b);
	return 0;
}

/**
 * @brief Render photography Golden Hour & Blue Hour summary (--photo).
 */
int format_photo(const struct cli_opts *opts,
		 const struct sunriset_date *dates, size_t ndates,
		 const struct sunriset_params *base_params)
{
	char tz_buf[32];
	size_t i;

	fmt_tz_label(opts, tz_buf, sizeof(tz_buf));
	if (opts->format == FMT_JSON) {
		printf("{\n  \"lat\": %.6f,\n  \"long\": %.6f,\n  \"grid\": \"%s\",\n"
		       "  \"tz\": \"%s\",\n  \"days\": [\n",
		       opts->lat, opts->lon, opts->grid, tz_buf);
	} else if (!opts->no_header) {
		printf("Photography Light Windows  %.4f%c, %.4f%c (%s)  TZ: %s\n",
		       fabs(opts->lat), opts->lat >= 0 ? 'N' : 'S',
		       fabs(opts->lon), opts->lon >= 0 ? 'E' : 'W',
		       opts->grid, tz_buf);
		printf("%-10s  %-13s  %-13s  %-8s  %-13s  %-13s\n",
		       "Date", "AM Blue", "AM Golden", "Noon",
		       "PM Golden", "PM Blue");
		printf("----------  -------------  -------------  --------  -------------  -------------\n");
	}

	for (i = 0; i < ndates; i++) {
		struct sunriset_params p = *base_params;
		struct sunriset_result r_m6, r_m4, r_off, r_p6;
		char b1[16], b2[16], b3[16], b4[16], b5[16], b6[16], bn[16];
		char am_b[32], am_g[32], pm_g[32], pm_b[32];

		if (opts->eu_dst)
			sunriset_dst_eu(dates[i].year, p.tz_offset_sec, &p.dst);
		else if (opts->us_dst)
			sunriset_dst_us(dates[i].year, p.tz_offset_sec, &p.dst);

		p.height_m = 0.0;
		p.screening_height_m = 0.0;
		p.no_refraction = 0;

		/* Photography windows: Blue Hour (-6..-4 deg) and Golden Hour (-4..+6 deg) */
		p.event = SUNRISET_EVENT_CIVIL;
		sunriset_calc(&dates[i], &p, &r_m6);

		p.event = SUNRISET_EVENT_CUSTOM;
		p.custom_angle_deg = -4.0;
		sunriset_calc(&dates[i], &p, &r_m4);

		p.event = SUNRISET_EVENT_OFFICIAL;
		sunriset_calc(&dates[i], &p, &r_off);

		p.event = SUNRISET_EVENT_CUSTOM;
		p.custom_angle_deg = 6.0;
		sunriset_calc(&dates[i], &p, &r_p6);

		fmt_time(&r_m6.sunrise, 0, 1, b1, sizeof(b1));
		fmt_time(&r_m4.sunrise, 0, 1, b2, sizeof(b2));
		fmt_time(&r_p6.sunrise, 0, 1, b3, sizeof(b3));
		fmt_time(&r_off.noon, 0, 1, bn, sizeof(bn));
		fmt_time(&r_p6.sunset, 0, 1, b4, sizeof(b4));
		fmt_time(&r_m4.sunset, 0, 1, b5, sizeof(b5));
		fmt_time(&r_m6.sunset, 0, 1, b6, sizeof(b6));

		snprintf(am_b, sizeof(am_b), "%s-%s", b1, b2);
		snprintf(am_g, sizeof(am_g), "%s-%s", b2, b3);
		snprintf(pm_g, sizeof(pm_g), "%s-%s", b4, b5);
		snprintf(pm_b, sizeof(pm_b), "%s-%s", b5, b6);

		if (opts->format == FMT_JSON) {
			printf("    {\"date\": \"%04d-%02d-%02d\", "
			       "\"am_blue\": \"%s\", \"am_golden\": \"%s\", "
			       "\"noon\": \"%s\", \"pm_golden\": \"%s\", "
			       "\"pm_blue\": \"%s\"}%s\n",
			       dates[i].year, dates[i].month, dates[i].day,
			       am_b, am_g, bn, pm_g, pm_b,
			       (i + 1 < ndates) ? "," : "");
		} else {
			printf("%04d-%02d-%02d  %-13s  %-13s  %-8s  %-13s  %-13s\n",
			       dates[i].year, dates[i].month, dates[i].day,
			       am_b, am_g, bn, pm_g, pm_b);
		}
	}

	if (opts->format == FMT_JSON)
		printf("  ]\n}\n");
	return 0;
}

/**
 * @brief Render dual-grid DX path and greyline overlap summary (--dx).
 */
int format_dx(const struct cli_opts *opts, const struct sunriset_date *d,
	      const struct sunriset_params *p1,
	      const struct sunriset_params *p2)
{
	struct sunriset_path path;
	struct sunriset_result r1, r2;
	struct sunriset_greyline_window wins[4];
	size_t nwins = 0, i;
	char tz_buf[32], r1s[24], s1s[24], r2s[24], s2s[24];

	sunriset_geodesic(opts->lat, opts->lon, opts->dx_lat, opts->dx_lon,
			  &path);
	sunriset_calc(d, p1, &r1);
	sunriset_calc(d, p2, &r2);
	sunriset_greyline_overlap(d, p1, p2, opts->greyline_half_min,
				  wins, &nwins);

	fmt_tz_label(opts, tz_buf, sizeof(tz_buf));
	fmt_time(&r1.sunrise, opts->show_seconds, 1, r1s, sizeof(r1s));
	fmt_time(&r1.sunset, opts->show_seconds, 1, s1s, sizeof(s1s));
	fmt_time(&r2.sunrise, opts->show_seconds, 1, r2s, sizeof(r2s));
	fmt_time(&r2.sunset, opts->show_seconds, 1, s2s, sizeof(s2s));

	if (opts->format == FMT_JSON) {
		printf("{\n"
		       "  \"date\": \"%04d-%02d-%02d\",\n"
		       "  \"qth\": {\"grid\": \"%s\", \"lat\": %.4f, \"long\": %.4f, "
		       "\"sunrise\": \"%s\", \"sunset\": \"%s\"},\n"
		       "  \"dx\": {\"grid\": \"%s\", \"lat\": %.4f, \"long\": %.4f, "
		       "\"sunrise_qth_tz\": \"%s\", \"sunset_qth_tz\": \"%s\"},\n"
		       "  \"path\": {\"distance_km\": %.1f, \"distance_mi\": %.1f, "
		       "\"bearing_short_deg\": %.1f, \"bearing_long_deg\": %.1f},\n"
		       "  \"greyline_half_min\": %.1f,\n"
		       "  \"overlaps\": [\n",
		       d->year, d->month, d->day,
		       opts->grid, opts->lat, opts->lon, r1s, s1s,
		       opts->dx_grid, opts->dx_lat, opts->dx_lon, r2s, s2s,
		       path.distance_km, path.distance_mi,
		       path.bearing_short_deg, path.bearing_long_deg,
		       opts->greyline_half_min);
		for (i = 0; i < nwins; i++) {
			struct sunriset_datetime us, ue;

			sunriset_epoch_to_datetime(wins[i].start_utc, &us);
			sunriset_epoch_to_datetime(wins[i].end_utc, &ue);
			printf("    {\"start_local\": \"%04d-%02d-%02dT%02d:%02d:%02d\", "
			       "\"end_local\": \"%04d-%02d-%02dT%02d:%02d:%02d\", "
			       "\"start_utc\": \"%02d:%02d\", \"end_utc\": \"%02d:%02d\", "
			       "\"duration_min\": %d, \"type\": \"%s/%s\"}%s\n",
			       wins[i].start_local.year, wins[i].start_local.month,
			       wins[i].start_local.day, wins[i].start_local.hour,
			       wins[i].start_local.min, wins[i].start_local.sec,
			       wins[i].end_local.year, wins[i].end_local.month,
			       wins[i].end_local.day, wins[i].end_local.hour,
			       wins[i].end_local.min, wins[i].end_local.sec,
			       us.hour, us.min, ue.hour, ue.min,
			       wins[i].duration_sec / 60,
			       wins[i].qth1_is_sunrise ? "sunrise" : "sunset",
			       wins[i].qth2_is_sunrise ? "sunrise" : "sunset",
			       (i + 1 < nwins) ? "," : "");
		}
		printf("  ]\n}\n");
		return 0;
	}

	printf("DX Greyline Path  %04d-%02d-%02d  (TZ: %s, +/-%.0fm band)\n",
	       d->year, d->month, d->day, tz_buf, opts->greyline_half_min);
	printf("QTH:      %s (%.4f%c, %.4f%c)   Rise %s  Set %s\n",
	       opts->grid, fabs(opts->lat), opts->lat >= 0 ? 'N' : 'S',
	       fabs(opts->lon), opts->lon >= 0 ? 'E' : 'W', r1s, s1s);
	printf("DX:       %s (%.4f%c, %.4f%c)   Rise %s  Set %s  (in QTH TZ)\n",
	       opts->dx_grid, fabs(opts->dx_lat), opts->dx_lat >= 0 ? 'N' : 'S',
	       fabs(opts->dx_lon), opts->dx_lon >= 0 ? 'E' : 'W', r2s, s2s);
	printf("Path:     %.1f km (%.1f mi)   SP %.1f\xc2\xb0 (%s)   LP %.1f\xc2\xb0 (%s)\n",
	       path.distance_km, path.distance_mi,
	       path.bearing_short_deg, compass_dir(path.bearing_short_deg),
	       path.bearing_long_deg, compass_dir(path.bearing_long_deg));
	printf("\nOverlapping Greyline Windows:\n");
	if (nwins == 0) {
		printf("  None on this date with +/-%.0f min window.\n",
		       opts->greyline_half_min);
	} else {
		for (i = 0; i < nwins; i++) {
			struct sunriset_datetime us, ue;

			sunriset_epoch_to_datetime(wins[i].start_utc, &us);
			sunriset_epoch_to_datetime(wins[i].end_utc, &ue);
			printf("  %02d:%02d-%02d:%02d local (%02d:%02d-%02d:%02d UTC)  "
			       "%2d min  [%s -> %s]\n",
			       wins[i].start_local.hour, wins[i].start_local.min,
			       wins[i].end_local.hour, wins[i].end_local.min,
			       us.hour, us.min, ue.hour, ue.min,
			       wins[i].duration_sec / 60,
			       wins[i].qth1_is_sunrise ? "QTH Sunrise" : "QTH Sunset",
			       wins[i].qth2_is_sunrise ? "DX Sunrise" : "DX Sunset");
		}
	}
	return 0;
}
