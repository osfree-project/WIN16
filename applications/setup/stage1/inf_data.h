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
 * @brief Parsed contents of the SETUP.INF [data] section.
 *
 * Numeric fields are zero when the corresponding key is absent. String
 * fields are NULL when absent and are allocated in far memory; release
 * them with InfFreeDataEntry(). The @c defdir field keeps its drive-letter
 * colon and must never be passed to remove_disk_prefix().
 */
typedef struct {
    /*! @brief Minimum free space for a 386 installation, in bytes. */
    long  neededspace386;
    /*! @brief Minimum free space for a 286 installation, in bytes. */
    long  neededspace286;
    /*! @brief Minimum free space for a network installation, in bytes. */
    long  neededspace_net;
    /*! @brief Default translation table (code page) when DOS reports none. */
    int   defxlat;
    /*! @brief Source disk number for @c logodata_2x_file, or 0 when absent. */
    int   logodata_2x_disk;
    /*! @brief Startup program name, used to launch Stage 2 (e.g. "WIN.COM"). */
    LPSTR startup;
    /*! @brief Default installation directory including drive letter. */
    LPSTR defdir;
    /*! @brief Short product name for screen messages. */
    LPSTR shortname;
    /*! @brief Long product name including version, for the welcome screen. */
    LPSTR welcome;
    /*! @brief Default language code; a key into the [language] section. */
    LPSTR deflang;
    /*! @brief Default keyboard DLL key; a key into [keyboard.tables]. */
    LPSTR defkeydll;
    /*! @brief Program invoked after setup completes. */
    LPSTR exec;
    /*! @brief Command-line arguments passed to @c exec. */
    LPSTR execcmd;
    /*! @brief Logo data file used when a 2.x display driver is installed. */
    LPSTR logodata_2x_file;
    /*! @brief Command line used to open the online documentation. */
    LPSTR readme;
} DATA_ENTRY;

/*!
 * @brief Applies one [data] line to an accumulating DATA_ENTRY.
 *
 * Recognises the fourteen documented [data] keys and stores the value in
 * the matching field. Leading whitespace is skipped before the comment
 * test, so indented comment lines are rejected. Lines without '=' are
 * rejected, which also discards orphan comment-continuation lines.
 * Values may be bare or double-quoted; only @c logodata_2x_file has its
 * disk prefix separated, all other values are stored verbatim.
 *
 * @param[in]     line  Raw line from the [data] section. Not modified.
 * @param[in,out] entry Structure to update. Must be zeroed by the caller
 *                      before the first call; the parser does not reset it.
 * @return TRUE when a known key was applied, FALSE otherwise.
 * @retval FALSE The line is empty, a comment, has no '=', carries an
 *               unknown key, or a far-memory allocation failed.
 * @note Unlike InfParseLanguageLine and InfParseKeyboardLine, this parser
 *       accumulates across calls and never clears @p entry. A repeated key
 *       overwrites the previous value and releases its far memory.
 */
BOOL InfParseDataLine(LPCSTR line, DATA_ENTRY FAR *entry);

/*!
 * @brief Releases every far string in a DATA_ENTRY and zeroes the structure.
 *
 * @param[in,out] entry Structure to release; may be NULL or already zeroed.
 */
void InfFreeDataEntry(DATA_ENTRY FAR *entry);

/*!
 * @brief Global parsed contents of the [data] section.
 *
 * Zero-initialised, filled by parse_data_section(), released by
 * free_resources(). Numeric fields stay zero when [data] is absent,
 * so callers must supply their own fallbacks.
 */
extern DATA_ENTRY g_data;

#endif
