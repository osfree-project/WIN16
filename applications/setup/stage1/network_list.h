/*!
 * @file network_list.h
 * @brief In-memory registry of network driver entries parsed from the
 *        [network] section of SETUP.INF.
 *
 * Each node describes one network configuration, storing its symbolic
 * name and seven driver-related far strings plus a variable-length list
 * of Virtual Display Driver (VDD) filenames. The list is populated by
 * parse_network_section() and consumed by the UI and configuration-
 * writing phases.
 */
#ifndef NETWORK_LIST_H
#define NETWORK_LIST_H

/*!
 * @brief Maximum number of VDD drivers that a single network entry can hold.
 */
#define MAX_VDD_COUNT 10

/*!
 * @brief Singly-linked list node describing one network configuration.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by network_list_clear(). Any field may be
 * NULL when the corresponding INF field was missing or empty.
 */
typedef struct NetworkEntry {
    /*! @brief Far-allocated symbolic name of the network (key before '='). */
    char far *name;
    /*! @brief Far-allocated network driver filename. */
    char far *driver_file;
    /*! @brief Far-allocated human-readable description of the network. */
    char far *description;
    /*! @brief Far-allocated help filename for this network. */
    char far *help_file;
    /*! @brief Far-allocated optional driver filename. */
    char far *opt_file;
    /*! @brief Far-allocated WIN.INI section name associated with this network. */
    char far *winini_sect_name;
    /*! @brief Far-allocated SYSTEM.INI section name associated with this network. */
    char far *sysini_sect_name;
    /*! @brief Array of far-allocated VDD driver filenames. */
    char far *vdd_list[MAX_VDD_COUNT];
    /*! @brief Actual number of VDD drivers stored in @c vdd_list. */
    int vdd_count;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct NetworkEntry *next;
} NetworkEntry;

/* Network list operations */

/*!
 * @brief Resets the network list to an empty state.
 *
 * Sets the head pointer to NULL and the size counter to zero. Does not
 * release any previously-allocated memory; call network_list_clear()
 * first when the list may contain entries.
 */
void network_list_init(void);

/*!
 * @brief Appends a new network entry to the tail of the list.
 *
 * Allocates a NetworkEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). NULL arguments
 * and failed allocations produce NULL fields rather than aborting. The
 * @p vdd_array contents are deep-copied up to @c MAX_VDD_COUNT entries.
 *
 * @param[in] name            Symbolic network name, or NULL.
 * @param[in] driver_file     Network driver filename, or NULL.
 * @param[in] description     Human-readable description, or NULL.
 * @param[in] help_file       Help filename, or NULL.
 * @param[in] opt_file        Optional driver filename, or NULL.
 * @param[in] winini_sect_name WIN.INI section name, or NULL.
 * @param[in] sysini_sect_name SYSTEM.INI section name, or NULL.
 * @param[in] vdd_array       Array of near-allocated VDD filenames; may be NULL.
 * @param[in] vdd_count       Number of entries in @p vdd_array.
 */
void network_list_add(const char* name, const char* driver_file, const char* description,
                      const char* help_file, const char* opt_file, const char* winini_sect_name,
                      const char* sysini_sect_name, char* vdd_array[], int vdd_count);

/*!
 * @brief Searches the list for an entry whose name matches @p name.
 *
 * Performs a linear scan comparing each far-allocated name with
 * _fstrcmp().
 *
 * @param[in] name Symbolic network name to search for.
 * @return Pointer to the matching NetworkEntry, or NULL when absent.
 * @retval NULL No entry with the given name was found in the list.
 */
NetworkEntry* network_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int network_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field (including
 * every populated element of @c vdd_list) and free() on the node itself.
 * Resets the head pointer to NULL and the size counter to zero on exit.
 * Safe to call on an already-empty list.
 */
void network_list_free(void);

/*!
@brief Returns the network entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching NetworkEntry, or NULL when out of range.
@retval NULL The index is negative or >= network_list_count().
*/
NetworkEntry *network_list_get(int index);

#endif
