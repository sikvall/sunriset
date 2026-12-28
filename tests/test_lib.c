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

	CHECK(strcmp(sunriset_version(), SUNRISET_VERSION) == 0,
	      "library version matches SUNRISET_VERSION");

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
	CHECK(sunriset_tz_from_lon(NAN) == 0, "lon NaN -> UTC+0");
	CHECK(sunriset_tz_from_lon(INFINITY) == 12 * 3600, "lon +Inf -> UTC+12");
	CHECK(sunriset_tz_from_lon(-INFINITY) == -12 * 3600, "lon -Inf -> UTC-12");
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
	CHECK(sunriset_latlon_to_grid(NAN, 0.0, 6, buf, sizeof(buf)) ==
	      SUNRISET_ERR_RANGE, "reject NaN lat in latlon_to_grid");
	CHECK(sunriset_latlon_to_grid(0.0, NAN, 6, buf, sizeof(buf)) ==
	      SUNRISET_ERR_RANGE, "reject NaN lon in latlon_to_grid");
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

	/* Degenerate start_utc == end_utc must not enable DST */
	{
		struct sunriset_dst degen = {
			1,
			{ 2026, 3, 29, 2, 0, 0 },
			{ 2026, 3, 29, 3, 0, 0 },
			3600
		};
		CHECK(sunriset_dst_validate(&degen, 3600) == SUNRISET_ERR_DST,
		      "reject start_utc == end_utc");
		CHECK(sunriset_dst_offset_at(&degen, 3600, 1774742400) == 0,
		      "degenerate DST returns 0");
	}

	/* EU DST rules across years and timezones (WET/CET/EET) */
	{
		struct sunriset_dst eu;
		int64_t ep;
		struct sunriset_datetime dt;

		/* 2026 CET (+01:00): Mar 29 02:00 -> Oct 25 03:00 */
		CHECK(sunriset_dst_eu(2026, 3600, &eu) == SUNRISET_OK,
		      "EU DST 2026 CET");
		CHECK(eu.enabled == 1 && eu.offset_sec == 3600,
		      "EU DST enabled +1h");
		CHECK(eu.start.year == 2026 && eu.start.month == 3 &&
		      eu.start.day == 29 && eu.start.hour == 2 &&
		      eu.start.min == 0, "EU DST 2026 CET start 03-29 02:00");
		CHECK(eu.end.year == 2026 && eu.end.month == 10 &&
		      eu.end.day == 25 && eu.end.hour == 3 &&
		      eu.end.min == 0, "EU DST 2026 CET end 10-25 03:00");

		/* Exact 01:00 UTC transition boundary */
		dt = (struct sunriset_datetime){ 2026, 3, 29, 0, 59, 59 };
		sunriset_datetime_to_epoch(&dt, &ep);
		CHECK(sunriset_dst_offset_at(&eu, 3600, ep) == 0,
		      "EU DST off at 00:59:59 UTC");
		CHECK(sunriset_dst_offset_at(&eu, 3600, ep + 1) == 3600,
		      "EU DST on at 01:00:00 UTC");

		dt = (struct sunriset_datetime){ 2026, 10, 25, 0, 59, 59 };
		sunriset_datetime_to_epoch(&dt, &ep);
		CHECK(sunriset_dst_offset_at(&eu, 3600, ep) == 3600,
		      "EU DST still on at Oct 00:59:59 UTC");
		CHECK(sunriset_dst_offset_at(&eu, 3600, ep + 1) == 0,
		      "EU DST off at Oct 01:00:00 UTC");

		/* 2024 WET (+00:00): Mar 31 01:00 -> Oct 27 02:00 */
		CHECK(sunriset_dst_eu(2024, 0, &eu) == SUNRISET_OK,
		      "EU DST 2024 WET");
		CHECK(eu.start.day == 31 && eu.start.hour == 1 &&
		      eu.end.day == 27 && eu.end.hour == 2,
		      "EU DST 2024 WET Mar 31 01:00 -> Oct 27 02:00");

		/* 2025 EET (+02:00): Mar 30 03:00 -> Oct 26 04:00 */
		CHECK(sunriset_dst_eu(2025, 7200, &eu) == SUNRISET_OK,
		      "EU DST 2025 EET");
		CHECK(eu.start.day == 30 && eu.start.hour == 3 &&
		      eu.end.day == 26 && eu.end.hour == 4,
		      "EU DST 2025 EET Mar 30 03:00 -> Oct 26 04:00");
	}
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

	/* Moonset during DST fall-back and spring-forward transition windows */
	{
		struct sunriset_moon_result m_std, m_fb, m_sf;

		d = (struct sunriset_date){ 2026, 3, 24 };
		p.dst.enabled = 0;
		CHECK(sunriset_moon_calc(&d, &p, &m_std) == SUNRISET_OK,
		      "moon DST ref");

		/* Fall-back at 04:00 DST (02:00 UTC), after moonset ~01:32 UTC */
		p.dst.enabled = 1;
		p.dst.start = (struct sunriset_datetime){ 2026, 1, 1, 2, 0, 0 };
		p.dst.end = (struct sunriset_datetime){ 2026, 3, 24, 4, 0, 0 };
		p.dst.offset_sec = 3600;
		CHECK(sunriset_moon_calc(&d, &p, &m_fb) == SUNRISET_OK,
		      "moon fall-back");
		CHECK(m_fb.moonset.valid &&
		      fabs(m_fb.moonset.utc_sec - m_std.moonset.utc_sec) < 2.0,
		      "fall-back moonset UTC matches std");
		CHECK(m_fb.moonset.hour == m_std.moonset.hour + 1,
		      "fall-back moonset local hour is in DST");

		/* Spring-forward at 03:00 STD (02:00 UTC), after moonset ~01:32 UTC */
		p.dst.start = (struct sunriset_datetime){ 2026, 3, 24, 3, 0, 0 };
		p.dst.end = (struct sunriset_datetime){ 2026, 10, 25, 3, 0, 0 };
		CHECK(sunriset_moon_calc(&d, &p, &m_sf) == SUNRISET_OK,
		      "moon spring-forward");
		CHECK(m_sf.moonset.valid &&
		      fabs(m_sf.moonset.utc_sec - m_std.moonset.utc_sec) < 2.0,
		      "spring-forward moonset UTC matches std");
		CHECK(m_sf.moonset.hour == m_std.moonset.hour,
		      "spring-forward pre-transition moonset stays in STD");
	}
}

static void test_new_features(void)
{
	struct sunriset_date d;
	struct sunriset_dst dst;
	struct sunriset_path path;
	struct sunriset_params p, p2;
	struct sunriset_result r;
	struct sunriset_sky_pos spos, mpos;
	struct sunriset_moon_phase_event mps[8];
	struct sunriset_greyline_window wins[4];
	size_t count = 0;
	int64_t ep1 = 0, ep2 = 0;
	double z_full = 0.0, z_scr = 0.0;

	/* sunriset_date_prev */
	d = (struct sunriset_date){ 2026, 1, 1 };
	CHECK(sunriset_date_prev(&d) == SUNRISET_OK, "date_prev jan 1");
	CHECK(d.year == 2025 && d.month == 12 && d.day == 31,
	      "date_prev rollover 2025-12-31");
	d = (struct sunriset_date){ 2024, 3, 1 };
	CHECK(sunriset_date_prev(&d) == SUNRISET_OK && d.month == 2 &&
	      d.day == 29, "date_prev leap feb 29");
	d = (struct sunriset_date){ 1583, 1, 1 };
	CHECK(sunriset_date_prev(&d) == SUNRISET_ERR_DATE,
	      "date_prev underflow 1583");

	/* sunriset_dst_us: 2026 -> 2nd Sun Mar (Mar 8), 1st Sun Nov (Nov 1) */
	CHECK(sunriset_dst_us(2026, -5 * 3600, &dst) == SUNRISET_OK,
	      "sunriset_dst_us 2026");
	CHECK(dst.enabled == 1 && dst.offset_sec == 3600, "us dst enabled");
	CHECK(dst.start.month == 3 && dst.start.day == 8 && dst.start.hour == 2,
	      "us dst 2026 starts Mar 8 02:00");
	CHECK(dst.end.month == 11 && dst.end.day == 1 && dst.end.hour == 2,
	      "us dst 2026 ends Nov 1 02:00");

	/* sunriset_geodesic: JP80tm (~60.52N, 17.62E) -> PM95vq (~35.69N, 139.79E) */
	{
		double lat1, lon1, lat2, lon2;

		sunriset_grid_to_latlon("JP80tm", &lat1, &lon1);
		sunriset_grid_to_latlon("PM95vq", &lat2, &lon2);
		CHECK(sunriset_geodesic(lat1, lon1, lat2, lon2, &path) ==
		      SUNRISET_OK, "geodesic JP80tm -> PM95vq");
		CHECK(path.distance_km > 8000.0 && path.distance_km < 8250.0,
		      "Stockholm-Tokyo distance ~8100 km");
		CHECK(path.bearing_short_deg > 35.0 &&
		      path.bearing_short_deg < 55.0,
		      "Stockholm-Tokyo short-path NE");
		CHECK(fabs(fmod(path.bearing_short_deg + 180.0, 360.0) -
			   path.bearing_long_deg) < 0.01,
		      "long-path = short-path + 180");
	}

	/* Solar azimuths, noon elevation, and screening height */
	memset(&p, 0, sizeof(p));
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = 3600;
	p.event = SUNRISET_EVENT_OFFICIAL;
	d = (struct sunriset_date){ 2026, 3, 20 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "equinox calc");
	CHECK(fabs(r.sunrise_az_deg - 90.0) < 2.0, "equinox sunrise ~90 deg E");
	CHECK(fabs(r.sunset_az_deg - 270.0) < 2.0, "equinox sunset ~270 deg W");
	CHECK(fabs(r.noon_el_deg - 29.5) < 1.0, "equinox noon el ~29.5 deg");

	d = (struct sunriset_date){ 2026, 6, 21 };
	CHECK(sunriset_calc(&d, &p, &r) == SUNRISET_OK, "solstice calc");
	CHECK(fabs(r.noon_el_deg - 52.94) < 0.5, "solstice noon el ~52.94 deg");

	p.height_m = 80000.0;
	p.no_refraction = 1;
	CHECK(sunriset_calc_zenith(&p, &z_full) == SUNRISET_OK, "80km zenith");
	p.screening_height_m = 30000.0;
	CHECK(sunriset_calc_zenith(&p, &z_scr) == SUNRISET_OK,
	      "80km with 30km screening");
	CHECK(z_scr < z_full && z_scr > 90.267,
	      "screening height reduces horizon dip");
	p.screening_height_m = 90000.0;
	CHECK(sunriset_calc_zenith(&p, &z_scr) == SUNRISET_ERR_INVALID,
	      "reject screening_height > height");

	/* sunriset_solar_position & sunriset_moon_position */
	{
		struct sunriset_datetime dt = { 2026, 6, 21, 10, 51, 0 };

		sunriset_datetime_to_epoch(&dt, &ep1);
		CHECK(sunriset_solar_position(ep1, 60.5, 17.6, &spos) ==
		      SUNRISET_OK, "solar_position solstice noon");
		CHECK(fabs(spos.elevation_deg - 52.94) < 0.5,
		      "solar_position elevation ~52.9 deg");
		CHECK(fabs(spos.subpoint_lat - 23.44) < 0.2,
		      "subsolar lat ~23.44N on solstice");

		CHECK(sunriset_moon_position(ep1, 60.5, 17.6, &mpos) ==
		      SUNRISET_OK, "moon_position");
		CHECK(mpos.azimuth_deg >= 0.0 && mpos.azimuth_deg < 360.0,
		      "moon azimuth in [0, 360)");
		CHECK(mpos.illumination_pct >= 0.0 &&
		      mpos.illumination_pct <= 100.0,
		      "moon illumination in [0, 100]");
		CHECK(strlen(sunriset_moon_phase_icon(SUNRISET_MOON_FULL)) == 4,
		      "moon icon UTF-8");
	}

	/* sunriset_moon_phases_in_range: Jan 2026 */
	{
		struct sunriset_datetime ds = { 2026, 1, 1, 0, 0, 0 };
		struct sunriset_datetime de = { 2026, 1, 31, 23, 59, 59 };
		int saw_full = 0, saw_new = 0;
		size_t i;

		sunriset_datetime_to_epoch(&ds, &ep1);
		sunriset_datetime_to_epoch(&de, &ep2);
		CHECK(sunriset_moon_phases_in_range(ep1, ep2, 0, NULL,
						    mps, 8, &count) ==
		      SUNRISET_OK, "moon_phases_in_range Jan 2026");
		CHECK(count == 4, "4 major moon phases in Jan 2026");
		for (i = 0; i < count; i++) {
			if (mps[i].phase == SUNRISET_MOON_FULL &&
			    mps[i].utc.day == 3)
				saw_full = 1;
			if (mps[i].phase == SUNRISET_MOON_NEW &&
			    mps[i].utc.day == 18)
				saw_new = 1;
		}
		CHECK(saw_full, "Full Moon on 2026-01-03");
		CHECK(saw_new, "New Moon on 2026-01-18");
	}

	/* sunriset_greyline_overlap */
	memset(&p, 0, sizeof(p));
	p.lat = 60.5;
	p.lon = 17.6;
	p.tz_offset_sec = 3600;
	p.event = SUNRISET_EVENT_OFFICIAL;
	p2 = p;
	d = (struct sunriset_date){ 2026, 3, 20 };
	CHECK(sunriset_greyline_overlap(&d, &p, &p2, 30.0, wins, &count) ==
	      SUNRISET_OK, "greyline overlap self");
	CHECK(count == 2 && wins[0].duration_sec == 3600 &&
	      wins[1].duration_sec == 3600,
	      "self greyline has two 60-min windows");
}

int main(void)
{
	test_calendar_and_tz();
	test_grid();
	test_solar_reference();
	test_dst_and_seasons();
	test_moon();
	test_new_features();

	printf("libsunriset tests: %d run, %d failed\n",
	       tests_run, tests_failed);
	return tests_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
