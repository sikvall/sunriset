/* SPDX-License-Identifier: MIT */
/**
 * @file main.c
 * @brief CLI entry point and date range driver for sunriset.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cli.h"
#include "version.h"

/**
 * @brief Compute the OS local timezone offset in seconds for a specific date.
 *
 * Evaluates local noon via mktime()/localtime_r() so per-day DST rules apply.
 *
 * @param d Target calendar date.
 * @return UTC offset in seconds.
 */
static int os_tz_offset_for_date(const struct sunriset_date *d)
{
	struct tm tm_local, tm_utc;
	struct sunriset_datetime dt_l, dt_u;
	int64_t ep_l = 0, ep_u = 0;
	time_t t;

	memset(&tm_local, 0, sizeof(tm_local));
	tm_local.tm_year = d->year - 1900;
	tm_local.tm_mon = d->month - 1;
	tm_local.tm_mday = d->day;
	tm_local.tm_hour = 12;
	tm_local.tm_isdst = -1;

	t = mktime(&tm_local);
	if (t == (time_t)-1)
		return 0;

	localtime_r(&t, &tm_local);
	gmtime_r(&t, &tm_utc);

	dt_l = (struct sunriset_datetime){
		tm_local.tm_year + 1900, tm_local.tm_mon + 1, tm_local.tm_mday,
		tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec
	};
	dt_u = (struct sunriset_datetime){
		tm_utc.tm_year + 1900, tm_utc.tm_mon + 1, tm_utc.tm_mday,
		tm_utc.tm_hour, tm_utc.tm_min, tm_utc.tm_sec
	};

	sunriset_datetime_to_epoch(&dt_l, &ep_l);
	sunriset_datetime_to_epoch(&dt_u, &ep_u);
	return (int)(ep_l - ep_u);
}

/**
 * @brief Determine today's calendar date in the active output timezone.
 * @param opts Parsed CLI options.
 * @return Current @ref sunriset_date.
 */
static struct sunriset_date get_today(const struct cli_opts *opts)
{
	time_t now = time(NULL);
	struct sunriset_date d;

	if (opts->tz_mode == TZ_MODE_LOCAL) {
		struct tm tm_now;

		localtime_r(&now, &tm_now);
		d.year = tm_now.tm_year + 1900;
		d.month = tm_now.tm_mon + 1;
		d.day = tm_now.tm_mday;
	} else {
		int off = opts->tz_offset_sec;
		struct sunriset_dst dst = opts->dst;
		int dst_off;
		struct sunriset_datetime dt;

		if (opts->eu_dst) {
			struct sunriset_datetime now_dt;

			sunriset_epoch_to_datetime((int64_t)now + off, &now_dt);
			sunriset_dst_eu(now_dt.year, off, &dst);
		}
		dst_off = sunriset_dst_offset_at(&dst, off, (int64_t)now);
		sunriset_epoch_to_datetime((int64_t)now + off + dst_off, &dt);
		d.year = dt.year;
		d.month = dt.month;
		d.day = dt.day;
	}
	return d;
}

/**
 * @brief Calculate solar (and optional lunar) data for one date and append to @p rows.
 * @param d Date to calculate.
 * @param opts Parsed CLI options.
 * @param params Solar/lunar parameters (tz_offset_sec updated for TZ_MODE_LOCAL).
 * @param rows Pointer to dynamic row array.
 * @param nrows Pointer to current row count.
 * @param cap Pointer to allocated row capacity.
 * @return 0 on success, -1 on calculation or allocation error.
 */
static int append_day(const struct sunriset_date *d,
		      const struct cli_opts *opts,
		      struct sunriset_params *params,
		      struct cli_day_row **rows, size_t *nrows, size_t *cap)
{
	struct cli_day_row row;
	int err;

	if (opts->tz_mode == TZ_MODE_LOCAL)
		params->tz_offset_sec = os_tz_offset_for_date(d);
	if (opts->eu_dst)
		sunriset_dst_eu(d->year, params->tz_offset_sec, &params->dst);

	memset(&row, 0, sizeof(row));
	err = sunriset_calc(d, params, &row.solar);
	if (err != SUNRISET_OK) {
		fprintf(stderr, "sunriset: calculation failed: %s\n",
			sunriset_strerror(err));
		return -1;
	}

	if (opts->include_moon) {
		err = sunriset_moon_calc(d, params, &row.moon);
		if (err != SUNRISET_OK) {
			fprintf(stderr, "sunriset: moon calculation failed: %s\n",
				sunriset_strerror(err));
			return -1;
		}
		row.has_moon = 1;
	}

	if (*nrows == *cap) {
		size_t ncap = *cap ? *cap * 2 : 32;
		struct cli_day_row *tmp = realloc(*rows, ncap * sizeof(*tmp));

		if (!tmp) {
			fprintf(stderr, "sunriset: out of memory\n");
			return -1;
		}
		*rows = tmp;
		*cap = ncap;
	}
	(*rows)[(*nrows)++] = row;
	return 0;
}

/**
 * @brief Check whether a given calendar date appears in the calculated row array.
 * @param rows Array of calculated rows.
 * @param nrows Number of rows.
 * @param d Date to search for.
 * @return 1 if present, 0 otherwise.
 */
static int rows_contain_date(const struct cli_day_row *rows, size_t nrows,
			     const struct sunriset_date *d)
{
	size_t i;

	for (i = 0; i < nrows; i++) {
		if (sunriset_date_cmp(&rows[i].solar.date, d) == 0)
			return 1;
	}
	return 0;
}

/**
 * @brief Main CLI entry point for sunriset.
 * @param argc Command-line argument count.
 * @param argv Command-line argument vector.
 * @return EXIT_SUCCESS on success, EXIT_FAILURE on error.
 */
int main(int argc, char **argv)
{
	struct cli_opts opts;
	struct sunriset_date today, start_d, end_d, cur;
	struct sunriset_params params;
	struct cli_day_row *rows = NULL;
	struct sunriset_season_event *seasons = NULL;
	size_t nrows = 0, cap = 0;
	size_t nseasons = 0, scap = 0;
	int min_year, max_year, y, err;

	if (cli_parse(argc, argv, &opts) != 0)
		return EXIT_FAILURE;

	if (opts.show_help) {
		cli_print_usage();
		return EXIT_SUCCESS;
	}
	if (opts.show_version) {
		printf("sunriset %s (built %s %s)\n%s\nLicense: %s\n",
		       SUNRISET_VERSION, SUNRISET_BUILD_DATE,
		       SUNRISET_BUILD_TIME, SUNRISET_COPYRIGHT,
		       SUNRISET_LICENSE);
		return EXIT_SUCCESS;
	}

	if (opts.tz_mode == TZ_MODE_LON)
		opts.tz_offset_sec = sunriset_tz_from_lon(opts.lon);

	if (opts.eu_dst) {
		opts.dst.enabled = 1;
		opts.dst.offset_sec = 3600;
	} else if (opts.dst.enabled) {
		err = sunriset_dst_validate(&opts.dst, opts.tz_offset_sec);
		if (err != SUNRISET_OK) {
			fprintf(stderr, "sunriset: %s\n",
				sunriset_strerror(err));
			return EXIT_FAILURE;
		}
	}

	today = get_today(&opts);

	switch (opts.date_mode) {
	case DATE_MODE_TODAY:
		start_d = today;
		end_d = today;
		break;
	case DATE_MODE_SINGLE:
		start_d = opts.date_start;
		end_d = opts.date_start;
		break;
	case DATE_MODE_RANGE:
		start_d = opts.date_start;
		end_d = opts.has_date_end ? opts.date_end : today;
		if (sunriset_date_cmp(&end_d, &start_d) < 0) {
			fprintf(stderr, "sunriset: --date-end must be >= --date-start\n");
			return EXIT_FAILURE;
		}
		break;
	case DATE_MODE_MONTH: {
		int yr = opts.has_year_val ? opts.year : today.year;

		if (!opts.has_month_val) {
			opts.months[0] = today.month;
			opts.num_months = 1;
		}
		start_d = (struct sunriset_date){ yr, opts.months[0], 1 };
		end_d = (struct sunriset_date){
			yr, opts.months[opts.num_months - 1],
			sunriset_days_in_month(yr, opts.months[opts.num_months - 1])
		};
		break;
	}
	case DATE_MODE_YEAR: {
		int yr = opts.has_year_val ? opts.year : today.year;

		start_d = (struct sunriset_date){ yr, 1, 1 };
		end_d = (struct sunriset_date){ yr, 12, 31 };
		break;
	}
	}

	/* Reject multi-year range with Southern Hemisphere DST wrap-around */
	if (opts.dst.enabled && !opts.eu_dst && start_d.year != end_d.year) {
		int64_t s_ep = 0, e_ep = 0;

		sunriset_datetime_to_epoch(&opts.dst.start, &s_ep);
		sunriset_datetime_to_epoch(&opts.dst.end, &e_ep);
		s_ep -= opts.tz_offset_sec;
		e_ep -= (opts.tz_offset_sec + opts.dst.offset_sec);
		if (e_ep < s_ep) {
			fprintf(stderr, "sunriset: multi-year range not supported with wrap-around DST (dst-end < dst-start)\n");
			return EXIT_FAILURE;
		}
	}

	memset(&params, 0, sizeof(params));
	params.lat = opts.lat;
	params.lon = opts.lon;
	params.height_m = opts.height_m;
	params.event = opts.event;
	params.custom_angle_deg = opts.custom_angle_deg;
	params.no_refraction = opts.no_refraction;
	params.tz_offset_sec = opts.tz_offset_sec;
	params.dst = opts.dst;

	min_year = start_d.year;
	max_year = end_d.year;

	if (opts.date_mode == DATE_MODE_MONTH) {
		int yr = start_d.year;
		int mi, day, dim;

		for (mi = 0; mi < opts.num_months; mi++) {
			int mo = opts.months[mi];

			dim = sunriset_days_in_month(yr, mo);
			for (day = 1; day <= dim; day++) {
				cur = (struct sunriset_date){ yr, mo, day };
				if (append_day(&cur, &opts, &params,
					       &rows, &nrows, &cap) != 0) {
					free(rows);
					return EXIT_FAILURE;
				}
			}
		}
	} else {
		cur = start_d;
		for (;;) {
			if (append_day(&cur, &opts, &params,
				       &rows, &nrows, &cap) != 0) {
				free(rows);
				return EXIT_FAILURE;
			}
			if (sunriset_date_cmp(&cur, &end_d) >= 0)
				break;
			if (sunriset_date_next(&cur) != SUNRISET_OK)
				break;
		}
	}

	/* Collect solstices & equinoxes falling on any calculated date */
	for (y = min_year; y <= max_year; y++) {
		struct sunriset_season_event evs[4];
		struct sunriset_dst yr_dst;
		const struct sunriset_dst *dst_ptr = NULL;
		int base_tz = opts.tz_offset_sec;
		int k;

		if (opts.eu_dst) {
			if (sunriset_dst_eu(y, base_tz, &yr_dst) == SUNRISET_OK)
				dst_ptr = &yr_dst;
		} else if (opts.dst.enabled) {
			dst_ptr = &opts.dst;
		}

		if (sunriset_seasons_for_year(y, base_tz, dst_ptr,
					      evs) != SUNRISET_OK)
			continue;

		for (k = 0; k < 4; k++) {
			struct sunriset_date sd;

			if (opts.tz_mode == TZ_MODE_LOCAL) {
				time_t t = (time_t)evs[k].utc_epoch;
				struct tm tm_l;

				if (localtime_r(&t, &tm_l)) {
					evs[k].local.year = tm_l.tm_year + 1900;
					evs[k].local.month = tm_l.tm_mon + 1;
					evs[k].local.day = tm_l.tm_mday;
					evs[k].local.hour = tm_l.tm_hour;
					evs[k].local.min = tm_l.tm_min;
					evs[k].local.sec = tm_l.tm_sec;
				}
			}

			sd.year = evs[k].local.year;
			sd.month = evs[k].local.month;
			sd.day = evs[k].local.day;

			if (rows_contain_date(rows, nrows, &sd)) {
				if (nseasons == scap) {
					size_t ncap = scap ? scap * 2 : 8;
					struct sunriset_season_event *tmp =
						realloc(seasons,
							ncap * sizeof(*seasons));

					if (!tmp) {
						free(seasons);
						free(rows);
						return EXIT_FAILURE;
					}
					seasons = tmp;
					scap = ncap;
				}
				seasons[nseasons++] = evs[k];
			}
		}
	}

	format_output(&opts, rows, nrows, seasons, nseasons);

	free(seasons);
	free(rows);
	return EXIT_SUCCESS;
}
