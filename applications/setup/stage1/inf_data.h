/*!
 * @file inf_data.h
 * @brief Public interface for the [data] section parser.
 *
 * Declares DATA_ENTRY and the accumulating line parser for the SETUP.INF
 * [data] section. Unlike the [language], [keyboard] and [country] sections,
 * which hold one record per line, [data] is a single dictionary whose keys
 * map to fixed fields of one structure.
 *
 * @note This header is a staging area. When inf_data.c moves into the
 *       setupinf library, these declarations merge into setupinf.h and
 *       this file is removed.
 */
#ifndef INF_DATA_H
#define INF_DATA_H

#include "setupinf.h"

/*!
 * @brief Global parsed contents of the [data] section.
 *
 * Zero-initialised, filled by parse_data_section(), released by
 * free_resources(). Numeric fields stay zero when [data] is absent,
 * so callers must supply their own fallbacks.
 */
extern DATA_ENTRY g_data;

#endif
