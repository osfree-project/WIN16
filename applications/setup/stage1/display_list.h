/*!
 * @file display_list.h
 * @brief In-memory registry of display driver entries parsed from the
 *        [display] section of SETUP.INF.
 *
 * Each node describes one display configuration, storing its symbolic
 * name and nine driver-related far strings (driver file, description,
 * resolution, grabbers, logo, VDD, EGA system file, and logo data).
 * The list is populated by parse_display_section() and consumed by
 * the UI and configuration-writing phases.
 */
#ifndef DISPLAY_LIST_H
#define DISPLAY_LIST_H

/*!
 * @brief Singly-linked list node describing one display configuration.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by display_list_free(). Any field may be
 * NULL when the corresponding INF field was missing or empty.
 */
typedef struct DisplayEntry {
    /*! @brief Far-allocated symbolic name of the display (key before '='). */
    char far *name;
    /*! @brief Far-allocated display driver filename (e.g. "vga.drv"). */
    char far *driver_file;
    /*! @brief Far-allocated human-readable description of the display. */
    char far *description;
    /*! @brief Far-allocated default resolution string (e.g. "640x480"). */
    char far *resolution;
    /*! @brief Far-allocated 286-mode grabber driver filename. */
    char far *grabber_286;
    /*! @brief Far-allocated logo code string. */
    char far *logo_code;
    /*! @brief Far-allocated Virtual Display Driver (VDD) filename. */
    char far *vdd_file;
    /*! @brief Far-allocated 386-enhanced-mode grabber driver filename. */
    char far *grabber_386;
    /*! @brief Far-allocated EGA system file filename. */
    char far *ega_sys;
    /*! @brief Far-allocated logo data file filename. */
    char far *logo_data;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct DisplayEntry *next;
} DisplayEntry;

/* Display list operations */

/*!
 * @brief Resets the display list to an empty state.
 *
 * Delegates to display_list_free() to release all existing nodes and
 * their far-allocated strings. Safe to call on an already-empty list.
 */
void display_list_init(void);

/*!
 * @brief Appends a new display entry to the tail of the list.
 *
 * Allocates a DisplayEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). NULL arguments
 * and failed allocations produce NULL fields rather than aborting.
 *
 * @param[in] name        Symbolic display name, or NULL.
 * @param[in] driver_file Display driver filename, or NULL.
 * @param[in] description Human-readable description, or NULL.
 * @param[in] resolution  Default resolution string, or NULL.
 * @param[in] grabber_286 286-mode grabber filename, or NULL.
 * @param[in] logo_code   Logo code string, or NULL.
 * @param[in] vdd_file    VDD filename, or NULL.
 * @param[in] grabber_386 386-mode grabber filename, or NULL.
 * @param[in] ega_sys     EGA system file filename, or NULL.
 * @param[in] logo_data   Logo data file filename, or NULL.
 */
void display_list_add(const char* name, const char* driver_file, const char* description,
                      const char* resolution, const char* grabber_286, const char* logo_code,
                      const char* vdd_file, const char* grabber_386, const char* ega_sys,
                      const char* logo_data);

/*!
 * @brief Searches the list for an entry whose name matches @p name.
 *
 * Performs a linear scan, converting each far-allocated name to a near
 * buffer before comparison with strcmp().
 *
 * @param[in] name Symbolic display name to search for.
 * @return Pointer to the matching DisplayEntry, or NULL when absent.
 * @retval NULL No entry with the given name was found in the list.
 */
DisplayEntry* display_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int display_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field and free() on
 * the node itself. Resets the head pointer to NULL and the size counter
 * to zero on exit. Safe to call on an already-empty list.
 */
void display_list_free(void);

/*!
@brief Returns the display entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching DisplayEntry, or NULL when out of range.
@retval NULL The index is negative or >= display_list_count().
*/
DisplayEntry *display_list_get(int index);

#endif
