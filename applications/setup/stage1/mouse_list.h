/*!
 * @file mouse_list.h
 * @brief In-memory registry of pointing-device entries parsed from the
 *        [pointing.device] section of SETUP.INF.
 *
 * Each node describes one mouse configuration, storing its symbolic name,
 * driver filename, human-readable description, optional Virtual Machine
 * Driver (VMD) filename, and DOS-mode driver filename. The list is
 * populated by parse_mouse_section() and consumed by the UI and
 * configuration-writing phases.
 */
#ifndef MOUSE_LIST_H
#define MOUSE_LIST_H

/*!
 * @brief Singly-linked list node describing one pointing-device entry.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by mouse_list_free(). The @c vmd and
 * @c dos_driver fields may be NULL when the corresponding INF field
 * was absent or empty.
 */
typedef struct MouseEntry {
    /*! @brief Far-allocated symbolic name of the pointing device (key before '='). */
    char far *name;
    /*! @brief Far-allocated Windows mouse driver filename (e.g. "mouse.drv"). */
    char far *driver_file;
    /*! @brief Far-allocated human-readable description of the pointing device. */
    char far *description;
    /*! @brief Far-allocated Virtual Machine Driver filename, or NULL. */
    char far *vmd;
    /*! @brief Far-allocated DOS-mode mouse driver filename, or NULL. */
    char far *dos_driver;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct MouseEntry *next;
} MouseEntry;

/* Mouse list operations */

/*!
 * @brief Resets the mouse list to an empty state.
 *
 * Delegates to mouse_list_free() to release all existing nodes and
 * their far-allocated strings. Safe to call on an already-empty list.
 */
void mouse_list_init(void);

/*!
 * @brief Appends a new mouse entry to the tail of the list.
 *
 * Allocates a MouseEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). When any of
 * @p name, @p driver_file, or @p description is NULL the call is
 * silently ignored. The @p vmd and @p dos_driver parameters are
 * optional and produce NULL fields when NULL or empty.
 *
 * @param[in] name        Symbolic mouse name, or NULL to reject.
 * @param[in] driver_file Mouse driver filename, or NULL to reject.
 * @param[in] description Human-readable description, or NULL to reject.
 * @param[in] vmd         VMD filename, or NULL/empty for no VMD.
 * @param[in] dos_driver  DOS-mode driver filename, or NULL/empty.
 */
void mouse_list_add(const char* name, const char* driver_file, const char* description,
                    const char* vmd, const char* dos_driver);

/*!
 * @brief Searches the list for an entry whose name matches @p name.
 *
 * Performs a linear scan comparing each far-allocated name with
 * _fstrcmp(). Returns NULL when @p name is NULL.
 *
 * @param[in] name Symbolic mouse name to search for.
 * @return Pointer to the matching MouseEntry, or NULL when absent.
 * @retval NULL The @p name argument is NULL or no matching entry exists.
 */
MouseEntry* mouse_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int mouse_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field and free()
 * on the node itself. Resets the head pointer to NULL and the count
 * to zero on exit. Safe to call on an already-empty list.
 */
void mouse_list_free(void);

/*!
@brief Returns the mouse entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching MouseEntry, or NULL when out of range.
@retval NULL The index is negative or >= mouse_list_count().
*/
MouseEntry *mouse_list_get(int index);
#endif
