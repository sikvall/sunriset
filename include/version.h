/* SPDX-License-Identifier: MIT */
/**
 * @file version.h
 * @brief Sole authority for sunriset version and build metadata.
 *
 * Copyright (c) 2026 Täpp-Anders Sikvall <anders@sikvall.se>
 */

#ifndef SUNRISET_VERSION_H
#define SUNRISET_VERSION_H

/** @brief Major version number. */
#define SUNRISET_VERSION_MAJOR	1
/** @brief Minor version number. */
#define SUNRISET_VERSION_MINOR	0
/** @brief Patch version number. */
#define SUNRISET_VERSION_PATCH	0
/** @brief Semantic version string. */
#define SUNRISET_VERSION	"1.0.0"

/** @brief Compiler build date string. */
#define SUNRISET_BUILD_DATE	__DATE__
/** @brief Compiler build time string. */
#define SUNRISET_BUILD_TIME	__TIME__

/** @brief Project author and contact address. */
#define SUNRISET_AUTHOR		"Täpp-Anders Sikvall <anders@sikvall.se>"
/** @brief Copyright notice string. */
#define SUNRISET_COPYRIGHT	"Copyright (c) 2026 " SUNRISET_AUTHOR
/** @brief SPDX license identifier. */
#define SUNRISET_LICENSE	"MIT"

#endif /* SUNRISET_VERSION_H */
