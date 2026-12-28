/* SPDX-License-Identifier: MIT */
/**
 * @file test_lib.c
 * @brief Unit and astronomical reference tests for libsunriset.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sunriset.h"

static int tests_run;
static int tests_failed;

#define CHECK(cond, msg) do {						\
	tests_run++;							\
	if (!(cond)) {							\
		fprintf(stderr, "FAIL [%s:%d]: %s\n",			\
			__FILE__, __LINE__, (msg));			\
		tests_failed++;						\
	}								\
} while (0)

/** @brief Verify calendar, epoch, and longitude timezone functions. */
static void test_calendar_and_tz(void)
{
	struct sunriset_date d;
	struct sunriset_datetime dt, dt2;
	int64_t epoch;

	CHECK(strcmp(sunriset_version(), "1.0.0") == 0, "library version 1.0.0");

	CHECK(sunriset_is_leap_year(2024) == 1, "2024 is leap year");
	CHECK(sunriset_is_leap_year(2026) == 0, "2026 is not leap year");
	CHECK(sunriset_is_leap_year(1900) == 0, "1900 is not leap year");
	CHECK(sunriset_is_leap_year(2000) == 1, "2000 is leap year");

	d = (struct sunriset_date){ 2024, 2, 29 };
	CHECK(sunriset_date_valid(&d) == 1, "2024-02-29 valid");
	d = (struct sunriset_date){ 2026, 2, 29 };
	CHECK(sunriset_date_valid(&d) == 0, "2026-02-29 invalid");

	d = (struct sunriset_date){ 2026, 12, 31 };
	CHECK(sunriset_date_next(&d) == SUNRISET_OK, "date_next dec 31");
	CHECK(d.year == 2027 && d.month == 1 && d.day == 1, "rollover 2027-01-01");

	dt = (struct sunriset_datetime){ 2026, 6, 21, 10, 24, 30 };
	CHECK(sunriset_datetime_to_epoch(&dt, &epoch) == SUNRISET_OK, "to_epoch");
	CHECK(sunriset_epoch_to_datetime(epoch, &dt2) == SUNRISET_OK, "from_epoch");
	CHECK(dt.year == dt2.year && dt.month == dt2.month &&
	      dt.day == dt2.day && dt.hour == dt2.hour &&
	      dt.min == dt2.min && dt.sec == dt2.sec, "epoch round-trip");

	/* Longitude timezone boundaries (+/-7.5 deg) */
	CHECK(sunriset_tz_from_lon(0.0) == 0, "lon 0 -> UTC+0");
	CHECK(sunriset_tz_from_lon(7.49) == 0, "lon 7.49 -> UTC+0");
	CHECK(sunriset_tz_from_lon(-7.5) == 0, "lon -7.5 -> UTC+0");
	CHECK(sunriset_tz_from_lon(7.5) == 3600, "lon 7.5 -> UTC+1");
	CHECK(sunriset_tz_from_lon(17.6) == 3600, "lon 17.6 -> UTC+1");
	CHECK(sunriset_tz_from_lon(-7.51) == -3600, "lon -7.51 -> UTC-1");
	CHECK(sunriset_tz_from_lon(180.0) == 12 * 3600, "lon 180 -> UTC+12");
	CHECK(sunriset_tz_from_lon(-180.0) == -12 * 3600, "lon -180 -> UTC-12");
}

static void test_grid(void)
{
	double lat, lon;
	char buf[16];

	CHECK(sunriset_grid_to_latlon("JP80tm", &lat, &lon) == SUNRISET_OK,
	      "decode JP80tm");
	CHECK(fabs(lat - 60.520833) < 0.01 && fabs(lon - 17.625) < 0.02,
	      "JP80tm lat/lon near 60.52N 17.62E");

	CHECK(sunriset_latlon_to_grid(60.5, 17.6, 6, buf, sizeof(buf)) ==
	      SUNRISET_OK, "encode 60.5, 17.6");
	CHECK(strcmp(buf, "JP80tm") == 0, "60.5, 17.6 -> JP80tm");

	CHECK(sunriset_grid_to_latlon("ZZ99", &lat, &lon) == SUNRISET_ERR_GRID,
	      "reject ZZ99");
	CHECK(sunriset_grid_to_latlon("JP80zz", &lat, &lon) == SUNRISET_ERR_GRID,
	      "reject JP80zz");
	CHECK(sunriset_grid_to_latlon("JP8", &lat, &lon) == SUNRISET_ERR_GRID,
	      "reject 3-char grid");
}

static void test_solar_reference(void)
{
	struct sunriset_params p;
	struct sunriset_date d;
	struct sunriset_result r, r_high, r_noref;
	int rise_min, set_min;

	/* Equator on March Equinox 2026-03-20 (UTC) */
	memset(&p, 0, sizeof(p));
	p.lat = 0.0;
	p.lon = 0.0;
	p.tz_offset_sec = 0;
	d = (struct sunriset_date){ 2026, 3, 20 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "equator equinox");
	CHECK(r.status == SUNRISET_STATUS_NORMAL, "equator normal");
	rise_min = r.sunrise.hour * 60 + r.sunrise.min;
	set_min = r.sunset.hour * 60 + r.sunset.min;
	CHECK(abs(rise_min - (6 * 60 + 4)) <= 2, "equator sunrise ~06:04 UTC");
	CHECK(abs(set_min - (18 * 60 + 11)) <= 2, "equator sunset ~18:11 UTC");

	/* Tromso (69.65N, 18.96E): Polar day in June, Polar night in Dec */
	p.lat = 69.65;
	p.lon = 18.96;
	p.tz_offset_sec = 3600;
	d = (struct sunriset_date){ 2026, 6, 21 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "tromso summer");
	CHECK(r.status == SUNRISET_STATUS_POLAR_DAY, "tromso polar day");
	CHECK(r.daylight_sec == 86400.0 && r.night_sec == 0.0, "polar day 24h");

	d = (struct sunriset_date){ 2026, 12, 21 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "tromso winter");
	CHECK(r.status == SUNRISET_STATUS_POLAR_NIGHT, "tromso polar night");
	CHECK(r.daylight_sec == 0.0 && r.night_sec == 86400.0, "polar night 0h");

	/* 60.5N, 17.6E winter solstice: 0m vs 80km D-layer vs no-refraction */
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = 3600;
	d = (struct sunriset_date){ 2026, 12, 21 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "60.5N winter 0m");

	p.height_m = 80000.0;
	CHECK(sunriset_calc(&d, &p, &r_high) == SUNRISET_OK, "60.5N winter 80km");
	CHECK(r_high.sunrise.local_sec < r.sunrise.local_sec - 3600.0,
	      "80km sunrise > 1h earlier in winter at 60.5N");
	CHECK(r_high.sunset.local_sec > r.sunset.local_sec + 3600.0,
	      "80km sunset > 1h later in winter at 60.5N");

	p.no_refraction = 1;
	CHECK(sunriset_calc(&d, &p, &r_noref) == SUNRISET_OK, "80km no-refrac");
	CHECK(r_noref.sunrise.local_sec > r_high.sunrise.local_sec,
	      "no-refraction sunrise is later than with refraction");

	/* Reject twilight + height */
	p.no_refraction = 0;
	p.event = SUNRISET_EVENT_CIVIL;
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_ERR_INVALID,
	      "reject civil twilight + height");
}

static void test_dst_and_seasons(void)
{
	struct sunriset_params p;
	struct sunriset_date d;
	struct sunriset_result r_std, r_dst;
	struct sunriset_season_event seasons[4];

	/* Sweden 2026 DST: 2026-03-29T02:00 -> 2026-10-25T03:00 */
	memset(&p, 0, sizeof(p));
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = 3600;
	p.dst.enabled = 1;
	p.dst.start = (struct sunriset_datetime){ 2026, 3, 29, 2, 0, 0 };
	p.dst.end = (struct sunriset_datetime){ 2026, 10, 25, 3, 0, 0 };
	p.dst.offset_sec = 3600;

	d = (struct sunriset_date){ 2026, 6, 21 };
	p.dst.enabled = 0;
	CHECK(sunriset_calc(&d, &p, &r_std) == SUNRISET_OK, "summer std");
	p.dst.enabled = 1;
	CHECK(sunriset_calc(&d, &p, &r_dst) == SUNRISET_OK, "summer dst");
	CHECK(fabs((r_dst.sunrise.local_sec - r_std.sunrise.local_sec) -
		   3600.0) < 1.0, "DST shifts sunrise +1h");
	CHECK(fabs(r_dst.daylight_sec - r_std.daylight_sec) < 1.0,
	      "DST does not change daylight length");

	/* 2026 Solstices & Equinoxes (UTC) */
	CHECK(sunriset_seasons_for_year(2026, 0, NULL, seasons) == SUNRISET_OK,
	      "seasons 2026");
	CHECK(seasons[0].utc.month == 3 && seasons[0].utc.day == 20 &&
	      seasons[0].utc.hour == 14 && abs(seasons[0].utc.min - 46) <= 3,
	      "March equinox 2026 ~2026-03-20 14:46 UTC");
	CHECK(seasons[1].utc.month == 6 && seasons[1].utc.day == 21 &&
	      seasons[1].utc.hour == 8 && abs(seasons[1].utc.min - 24) <= 3,
	      "June solstice 2026 ~2026-06-21 08:24 UTC");
	CHECK(seasons[2].utc.month == 9 && seasons[2].utc.day == 23 &&
	      seasons[2].utc.hour == 0 && abs(seasons[2].utc.min - 5) <= 3,
	      "Sept equinox 2026 ~2026-09-23 00:05 UTC");
	CHECK(seasons[3].utc.month == 12 && seasons[3].utc.day == 21 &&
	      seasons[3].utc.hour == 20 && abs(seasons[3].utc.min - 50) <= 3,
	      "Dec solstice 2026 ~2026-12-21 20:50 UTC");
}

static void test_moon(void)
{
	struct sunriset_params p;
	struct sunriset_date d;
	struct sunriset_moon_result m;

	memset(&p, 0, sizeof(p));
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = 3600;

	/* Full Moon: 2026-01-03 */
	d = (struct sunriset_date){ 2026, 1, 3 };
	CHECK(sunriset_moon_calc(&d, &p, &m) == SUNRISET_OK, "moon full");
	CHECK(m.illumination_pct > 98.0, "full moon > 98% illuminated");
	CHECK(m.phase == SUNRISET_MOON_FULL, "phase is Full Moon");
	CHECK(m.quarter == 2 || m.quarter == 3, "full moon is Q2 or Q3");
	CHECK(m.moonrise.valid || m.moonset.valid, "moon has rise or set");

	/* New Moon: 2026-01-18 */
	d = (struct sunriset_date){ 2026, 1, 18 };
	CHECK(sunriset_moon_calc(&d, &p, &m) == SUNRISET_OK, "moon new");
	CHECK(m.illumination_pct < 2.0, "new moon < 2% illuminated");
	CHECK(m.phase == SUNRISET_MOON_NEW, "phase is New Moon");
}

int main(void)
{
	test_calendar_and_tz();
	test_grid();
	test_solar_reference();
	test_dst_and_seasons();
	test_moon();

	printf("libsunriset tests: %d run, %d failed\n",
	       tests_run, tests_failed);
	return tests_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
