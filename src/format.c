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
static int col_width_table(enum cli_col col, int show_sec)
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
		return show_sec ? 8 : 8;
	case COL_MOON:
		return 8;
	case COL_STATUS:
		return 11;
	default:
		return 8;
	}
}

/**
 * @brief Format a single cell value for table or CSV/JSON output.
 * @param row Daily calculation row.
 * @param col Column to format.
 * @param show_sec Non-zero for seconds precision.
 * @param is_table Non-zero for table formatting, 0 for CSV/JSON.
 * @param buf Destination buffer.
 * @param sz Buffer size in bytes.
 */
static void fmt_cell(const struct cli_day_row *row, enum cli_col col,
		     int show_sec, int is_table, char *buf, size_t sz)
{
	char d_buf[16], n_buf[16];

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

			if (is_table)
				snprintf(buf, sz, "%3d%% Q%d", pct,
					 row->moon.quarter);
			else
				snprintf(buf, sz, "%d%% Q%d", pct,
					 row->moon.quarter);
		} else {
			buf[0] = '\0';
		}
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
		int w = col_width_table(opts->cols[c], opts->show_seconds);

		printf("%-*s%s", w,
		       col_header_table(opts->cols[c], opts->event),
		       (c + 1 < opts->num_cols) ? "  " : "\n");
	}
	for (c = 0; c < opts->num_cols; c++) {
		int w = col_width_table(opts->cols[c], opts->show_seconds);
		int k;

		for (k = 0; k < w; k++)
			putchar('-');
		printf("%s", (c + 1 < opts->num_cols) ? "  " : "\n");
	}
}

/**
 * @brief Render rows and seasonal events as an aligned text table.
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 * @param seasons Solstice/equinox events within the range.
 * @param nseasons Number of seasonal events.
 */
static void print_table(const struct cli_opts *opts,
			const struct cli_day_row *rows, size_t nrows,
			const struct sunriset_season_event *seasons,
			size_t nseasons)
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
		else if (opts->dst.enabled)
			printf(" (DST +%02d:%02d)",
			       opts->dst.offset_sec / 3600,
			       (opts->dst.offset_sec % 3600) / 60);
		if (opts->height_m > 0.0)
			printf("  Height: %.1fm", opts->height_m);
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
			char cell[32];
			int w = col_width_table(opts->cols[c],
						opts->show_seconds);

			fmt_cell(&rows[r], opts->cols[c], opts->show_seconds,
				 1, cell, sizeof(cell));
			printf("%-*s%s", w, cell,
			       (c + 1 < opts->num_cols) ? "  " : "");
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
			char cell[48];

			fmt_cell(&rows[r], opts->cols[c], opts->show_seconds,
				 0, cell, sizeof(cell));
			printf("%s%s", cell,
			       (c + 1 < opts->num_cols) ? "," : "\n");
		}
	}
}

/**
 * @brief Render metadata, seasonal events, and daily rows as a JSON object.
 * @param opts Parsed CLI options.
 * @param rows Daily calculation rows.
 * @param nrows Number of rows.
 * @param seasons Solstice/equinox events within the range.
 * @param nseasons Number of seasonal events.
 */
static void print_json(const struct cli_opts *opts,
		       const struct cli_day_row *rows, size_t nrows,
		       const struct sunriset_season_event *seasons,
		       size_t nseasons)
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
	       "  \"event\": \"%s\",\n"
	       "  \"zenith_deg\": %.4f,\n",
	       opts->lat, opts->lon, opts->grid, tz_buf,
	       opts->height_m, event_name(opts->event), zenith);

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

	printf("  \"days\": [\n");
	for (r = 0; r < nrows; r++) {
		printf("    {");
		for (c = 0; c < opts->num_cols; c++) {
			char cell[48];
			enum cli_col col = opts->cols[c];
			const char *key = col_key_machine(col);

			fmt_cell(&rows[r], col, opts->show_seconds,
				 0, cell, sizeof(cell));
			if (col == COL_MOON && rows[r].has_moon) {
				printf("\"%s\": {\"illumination_pct\": %.1f, "
				       "\"quarter\": %d}",
				       key, rows[r].moon.illumination_pct,
				       rows[r].moon.quarter);
			} else if ((col == COL_SUNRISE || col == COL_SUNSET ||
				    col == COL_MOONRISE || col == COL_MOONSET) &&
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
 * @return 0 on success.
 */
int format_output(const struct cli_opts *opts,
		  const struct cli_day_row *rows, size_t nrows,
		  const struct sunriset_season_event *seasons,
		  size_t nseasons)
{
	switch (opts->format) {
	case FMT_TABLE:
		print_table(opts, rows, nrows, seasons, nseasons);
		break;
	case FMT_CSV:
		print_csv(opts, rows, nrows);
		break;
	case FMT_JSON:
		print_json(opts, rows, nrows, seasons, nseasons);
		break;
	}
	return 0;
}
