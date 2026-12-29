/* SPDX-License-Identifier: MIT */
/**
 * @file main.c
 * @brief CLI entry point and date range driver for sunriset.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "cli.h"
#include "version.h"

/** @brief Signal flag set on SIGINT/SIGTERM to exit --watch loop cleanly. */
static volatile sig_atomic_t watch_stop;

/**
 * @brief Signal handler for SIGINT/SIGTERM in --watch mode.
 * @param sig Signal number (unused).
 */
static void handle_watch_signal(int sig)
{
	(void)sig;
	watch_stop = 1;
}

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

	/* Probe local noon with tm_isdst=-1 so 00:00-03:00 DST transitions do not skew the date */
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
		} else if (opts->us_dst) {
			struct sunriset_datetime now_dt;

			sunriset_epoch_to_datetime((int64_t)now + off, &now_dt);
			sunriset_dst_us(now_dt.year, off, &dst);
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
 * @brief Resolve the target UTC epoch and local datetime for --now / --at / --map.
 * @param opts Parsed CLI options.
 * @param target_date Target calendar date.
 * @param utc_epoch Output UTC epoch timestamp.
 * @param local_dt Output local wall-clock datetime.
 */
static void resolve_instant(const struct cli_opts *opts,
			    const struct sunriset_date *target_date,
			    int64_t *utc_epoch,
			    struct sunriset_datetime *local_dt)
{
	if (!opts->has_at_time && opts->date_mode == DATE_MODE_TODAY) {
		time_t now = time(NULL);

		*utc_epoch = (int64_t)now;
		if (opts->tz_mode == TZ_MODE_LOCAL) {
			struct tm tm_l;

			localtime_r(&now, &tm_l);
			*local_dt = (struct sunriset_datetime){
				tm_l.tm_year + 1900, tm_l.tm_mon + 1,
				tm_l.tm_mday, tm_l.tm_hour, tm_l.tm_min,
				tm_l.tm_sec
			};
		} else {
			int off = opts->tz_offset_sec;
			struct sunriset_dst dst = opts->dst;
			int dst_off;

			if (opts->eu_dst)
				sunriset_dst_eu(target_date->year, off, &dst);
			else if (opts->us_dst)
				sunriset_dst_us(target_date->year, off, &dst);
			dst_off = sunriset_dst_offset_at(&dst, off, *utc_epoch);
			sunriset_epoch_to_datetime(*utc_epoch + off + dst_off,
						   local_dt);
		}
		return;
	}

	*local_dt = (struct sunriset_datetime){
		target_date->year, target_date->month, target_date->day,
		opts->has_at_time ? opts->at_hour : 12,
		opts->has_at_time ? opts->at_min : 0,
		opts->has_at_time ? opts->at_sec : 0
	};

	if (opts->tz_mode == TZ_MODE_LOCAL) {
		struct tm tm_l;
		time_t t;

		memset(&tm_l, 0, sizeof(tm_l));
		tm_l.tm_year = local_dt->year - 1900;
		tm_l.tm_mon = local_dt->month - 1;
		tm_l.tm_mday = local_dt->day;
		tm_l.tm_hour = local_dt->hour;
		tm_l.tm_min = local_dt->min;
		tm_l.tm_sec = local_dt->sec;
		tm_l.tm_isdst = -1;
		t = mktime(&tm_l);
		*utc_epoch = (int64_t)t;
	} else {
		int64_t wall_ep = 0;
		int off = opts->tz_offset_sec;
		struct sunriset_dst dst = opts->dst;
		int dst_off;

		sunriset_datetime_to_epoch(local_dt, &wall_ep);
		if (opts->eu_dst)
			sunriset_dst_eu(local_dt->year, off, &dst);
		else if (opts->us_dst)
			sunriset_dst_us(local_dt->year, off, &dst);
		/* Probe UTC assuming DST first so wall times inside DST resolve with the DST offset */
		dst_off = sunriset_dst_offset_at(&dst, off,
						 wall_ep - off - dst.offset_sec);
		*utc_epoch = wall_ep - off - dst_off;
	}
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
		      int need_bar, int need_delta,
		      struct cli_day_row **rows, size_t *nrows, size_t *cap)
{
	struct cli_day_row row;
	int err;

	if (opts->tz_mode == TZ_MODE_LOCAL)
		params->tz_offset_sec = os_tz_offset_for_date(d);
	if (opts->eu_dst)
		sunriset_dst_eu(d->year, params->tz_offset_sec, &params->dst);
	else if (opts->us_dst)
		sunriset_dst_us(d->year, params->tz_offset_sec, &params->dst);

	memset(&row, 0, sizeof(row));
	err = sunriset_calc(d, params, &row.solar);
	if (err != SUNRISET_OK) {
		fprintf(stderr, "sunriset: calculation failed: %s\n",
			sunriset_strerror(err));
		return -1;
	}

	if (need_bar) {
		struct sunriset_params cp = *params;

		/* Civil twilight (-6 deg) rejects height/refraction overrides in sunriset_calc_zenith() */
		cp.height_m = 0.0;
		cp.screening_height_m = 0.0;
		cp.no_refraction = 0;
		cp.event = SUNRISET_EVENT_CIVIL;
		if (sunriset_calc(d, &cp, &row.civil) == SUNRISET_OK)
			row.has_civil = 1;
	}

	if (need_delta) {
		struct sunriset_date prev_d = *d;
		struct sunriset_result prev_r;
		struct sunriset_params pp = *params;

		if (sunriset_date_prev(&prev_d) == SUNRISET_OK) {
			if (opts->tz_mode == TZ_MODE_LOCAL)
				pp.tz_offset_sec = os_tz_offset_for_date(&prev_d);
			if (opts->eu_dst)
				sunriset_dst_eu(prev_d.year, pp.tz_offset_sec,
						&pp.dst);
			else if (opts->us_dst)
				sunriset_dst_us(prev_d.year, pp.tz_offset_sec,
						&pp.dst);
			if (sunriset_calc(&prev_d, &pp, &prev_r) == SUNRISET_OK) {
				row.prev_daylight_sec = prev_r.daylight_sec;
				row.has_prev_daylight = 1;
			}
		}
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
 * @brief Execute one complete calculation and rendering pass.
 * @param opts_in Base parsed CLI options.
 * @return EXIT_SUCCESS on success, EXIT_FAILURE on error.
 */
static int run_once(const struct cli_opts *opts_in)
{
	struct cli_opts opts = *opts_in;
	struct sunriset_date today, start_d, end_d, cur;
	struct sunriset_params params;
	struct cli_day_row *rows = NULL;
	struct sunriset_season_event *seasons = NULL;
	struct sunriset_moon_phase_event *moon_phases = NULL;
	size_t nrows = 0, cap = 0;
	size_t nseasons = 0, scap = 0;
	size_t nmoon_phases = 0;
	int min_year, max_year, y, err, c;
	int need_bar = 0, need_delta = 0;

	if (opts.tz_mode == TZ_MODE_LON)
		opts.tz_offset_sec = sunriset_tz_from_lon(opts.lon);

	if (opts.eu_dst || opts.us_dst) {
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
	if (opts.dst.enabled && !opts.eu_dst && !opts.us_dst &&
	    start_d.year != end_d.year) {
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
	params.screening_height_m = opts.screening_height_m;
	params.event = opts.event;
	params.custom_angle_deg = opts.custom_angle_deg;
	params.no_refraction = opts.no_refraction;
	params.tz_offset_sec = opts.tz_offset_sec;
	params.dst = opts.dst;

	/* Dispatch special modes (--now/--at, --map, --photo, --dx) */
	if (opts.mode_now || opts.mode_map) {
		int64_t utc_ep = 0;
		struct sunriset_datetime local_dt;

		resolve_instant(&opts, &start_d, &utc_ep, &local_dt);

		if (opts.mode_now) {
			struct sunriset_result today_sol, prev_sol;
			struct sunriset_moon_result today_moon;
			struct sunriset_sky_pos sun_pos, moon_pos;
			struct sunriset_date prev_d = start_d;

			if (opts.tz_mode == TZ_MODE_LOCAL)
				params.tz_offset_sec =
					os_tz_offset_for_date(&start_d);
			if (opts.eu_dst)
				sunriset_dst_eu(start_d.year,
						params.tz_offset_sec,
						&params.dst);
			else if (opts.us_dst)
				sunriset_dst_us(start_d.year,
						params.tz_offset_sec,
						&params.dst);

			if (sunriset_calc(&start_d, &params, &today_sol) != SUNRISET_OK ||
			    sunriset_moon_calc(&start_d, &params, &today_moon) != SUNRISET_OK) {
				fprintf(stderr, "sunriset: snapshot calculation failed\n");
				return EXIT_FAILURE;
			}
			prev_sol = today_sol;
			if (sunriset_date_prev(&prev_d) == SUNRISET_OK)
				sunriset_calc(&prev_d, &params, &prev_sol);

			sunriset_solar_position(utc_ep, opts.lat, opts.lon,
						&sun_pos);
			sunriset_moon_position(utc_ep, opts.lat, opts.lon,
					       &moon_pos);
			format_snapshot(&opts, utc_ep, &local_dt, &today_sol,
					prev_sol.daylight_sec, &sun_pos,
					&moon_pos, &today_moon);
			if (opts.mode_map)
				putchar('\n');
		}
		if (opts.mode_map)
			render_world_map(&opts, utc_ep, &local_dt);
		return EXIT_SUCCESS;
	}

	if (opts.has_dx) {
		struct sunriset_params p2 = params;

		if (opts.tz_mode == TZ_MODE_LOCAL)
			params.tz_offset_sec = os_tz_offset_for_date(&start_d);
		if (opts.eu_dst)
			sunriset_dst_eu(start_d.year, params.tz_offset_sec,
					&params.dst);
		else if (opts.us_dst)
			sunriset_dst_us(start_d.year, params.tz_offset_sec,
					&params.dst);
		p2.lat = opts.dx_lat;
		p2.lon = opts.dx_lon;
		p2.tz_offset_sec = params.tz_offset_sec;
		p2.dst = params.dst;
		format_dx(&opts, &start_d, &params, &p2);
		return EXIT_SUCCESS;
	}

	if (opts.mode_photo) {
		struct sunriset_date *dates = NULL;
		size_t nd = 0, dcap = 0;

		if (opts.tz_mode == TZ_MODE_LOCAL)
			params.tz_offset_sec = os_tz_offset_for_date(&start_d);
		cur = start_d;
		for (;;) {
			if (nd == dcap) {
				size_t nc = dcap ? dcap * 2 : 32;
				struct sunriset_date *tmp =
					realloc(dates, nc * sizeof(*tmp));
				if (!tmp) {
					free(dates);
					return EXIT_FAILURE;
				}
				dates = tmp;
				dcap = nc;
			}
			dates[nd++] = cur;
			if (sunriset_date_cmp(&cur, &end_d) >= 0)
				break;
			if (sunriset_date_next(&cur) != SUNRISET_OK)
				break;
		}
		format_photo(&opts, dates, nd, &params);
		free(dates);
		return EXIT_SUCCESS;
	}

	for (c = 0; c < opts.num_cols; c++) {
		if (opts.cols[c] == COL_BAR)
			need_bar = 1;
		if (opts.cols[c] == COL_DELTA)
			need_delta = 1;
	}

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
					       need_bar, need_delta,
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
				       need_bar, need_delta,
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
		} else if (opts.us_dst) {
			if (sunriset_dst_us(y, base_tz, &yr_dst) == SUNRISET_OK)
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

	/* Collect major Moon phases within the range when -M/--moon is active */
	if (opts.include_moon && nrows > 0) {
		struct sunriset_datetime dt_s = {
			start_d.year, start_d.month, start_d.day, 0, 0, 0
		};
		struct sunriset_datetime dt_e = {
			end_d.year, end_d.month, end_d.day, 23, 59, 59
		};
		int64_t ep_s = 0, ep_e = 0;
		size_t max_mp = 64 * (size_t)(max_year - min_year + 1);
		struct sunriset_dst mp_dst;
		const struct sunriset_dst *dst_ptr = NULL;

		if (max_mp > 512)
			max_mp = 512;
		moon_phases = calloc(max_mp, sizeof(*moon_phases));
		if (moon_phases &&
		    sunriset_datetime_to_epoch(&dt_s, &ep_s) == SUNRISET_OK &&
		    sunriset_datetime_to_epoch(&dt_e, &ep_e) == SUNRISET_OK) {
			size_t raw_n = 0, m, kept = 0;

			if (opts.eu_dst) {
				if (sunriset_dst_eu(start_d.year,
						    opts.tz_offset_sec,
						    &mp_dst) == SUNRISET_OK)
					dst_ptr = &mp_dst;
			} else if (opts.us_dst) {
				if (sunriset_dst_us(start_d.year,
						    opts.tz_offset_sec,
						    &mp_dst) == SUNRISET_OK)
					dst_ptr = &mp_dst;
			} else if (opts.dst.enabled) {
				dst_ptr = &opts.dst;
			}

			/* Pad UTC window by +-1 day so phases near local midnight are not missed */
			sunriset_moon_phases_in_range(
				ep_s - 86400, ep_e + 86400,
				opts.tz_offset_sec, dst_ptr,
				moon_phases, max_mp, &raw_n);

			for (m = 0; m < raw_n; m++) {
				struct sunriset_date md;

				if (opts.tz_mode == TZ_MODE_LOCAL) {
					time_t t = (time_t)moon_phases[m].utc_epoch;
					struct tm tm_l;

					if (localtime_r(&t, &tm_l)) {
						moon_phases[m].local.year =
							tm_l.tm_year + 1900;
						moon_phases[m].local.month =
							tm_l.tm_mon + 1;
						moon_phases[m].local.day =
							tm_l.tm_mday;
						moon_phases[m].local.hour =
							tm_l.tm_hour;
						moon_phases[m].local.min =
							tm_l.tm_min;
						moon_phases[m].local.sec =
							tm_l.tm_sec;
					}
				}
				md.year = moon_phases[m].local.year;
				md.month = moon_phases[m].local.month;
				md.day = moon_phases[m].local.day;
				if (rows_contain_date(rows, nrows, &md))
					moon_phases[kept++] = moon_phases[m];
			}
			nmoon_phases = kept;
		}
	}

	format_output(&opts, rows, nrows, seasons, nseasons,
		      moon_phases, nmoon_phases);

	free(moon_phases);
	free(seasons);
	free(rows);
	return EXIT_SUCCESS;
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
	if (opts.config_create) {
		return cli_create_config(opts.config_path[0] ?
					 opts.config_path : NULL) == 0
		       ? EXIT_SUCCESS : EXIT_FAILURE;
	}
	if (opts.query_config) {
		return cli_query_config(opts.config_path[0] ?
					opts.config_path : NULL) == 0
		       ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	if (!opts.watch_mode)
		return run_once(&opts);

	/* Continuous --watch refresh loop */
	{
		struct sigaction sa;
		int is_tty = isatty(STDOUT_FILENO);
		int rc = EXIT_SUCCESS;

		memset(&sa, 0, sizeof(sa));
		sa.sa_handler = handle_watch_signal;
		sigaction(SIGINT, &sa, NULL);
		sigaction(SIGTERM, &sa, NULL);

		if (is_tty)
			fputs("\033[?25l", stdout); /* hide cursor */

		while (!watch_stop) {
			struct timespec ts;

			if (is_tty)
				fputs("\033[2J\033[H", stdout); /* clear screen & cursor home */

			rc = run_once(&opts);
			if (rc != EXIT_SUCCESS)
				break;

			if (!opts.no_header && opts.format == FMT_TABLE) {
				if (opts.watch_interval_sec % 60 == 0)
					printf("\nRefreshing every %d min — press Ctrl+C to quit\n",
					       opts.watch_interval_sec / 60);
				else
					printf("\nRefreshing every %d s — press Ctrl+C to quit\n",
					       opts.watch_interval_sec);
			}
			fflush(stdout);

			ts.tv_sec = opts.watch_interval_sec;
			ts.tv_nsec = 0;
			nanosleep(&ts, NULL);
		}

		if (is_tty) {
			fputs("\033[?25h", stdout); /* restore cursor */
			fflush(stdout);
		}
		return rc;
	}
}
