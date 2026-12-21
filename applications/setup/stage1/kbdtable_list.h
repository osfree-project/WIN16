/*!
 * @file kbdtable_list.h
 * @brief In-memory registry of keyboard layout tables parsed from the
 *        [keyboard.tables] section of SETUP.INF.
 *
 * Each node maps a table key (beldll, usadll, nodll, ...) to its DLL
 * filename and human-readable layout name. Entries are referenced by
 * [keyboard.types] through their key and selected by [data].defkeydll.
 */
#ifndef KBDTABLE_LIST_H
#define KBDTABLE_LIST_H

/*!
 * @brief Singly-linked list node describing one keyboard layout table.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by kbdtable_list_free(). The @c dll field is
 * NULL when the INF supplies an empty file field, as for the nodll key.
 */
typedef struct KbdTableEntry {
    /*! @brief Far-allocated table key, as written before '=' in the INF. */
    char far *name;
    /*! @brief Far-allocated DLL filename, or NULL when the layout needs none.
     *  @note The disk prefix is retained: the parser stores "2:kbdbe.dll"
     *        verbatim, so callers must strip it before use. */
    char far *dll;
    /*! @brief Far-allocated human-readable layout name, or NULL when absent. */
    char far *description;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct KbdTableEntry *next;
} KbdTableEntry;

/* Keyboard table list operations */

/*!
 * @brief Resets the table list to an empty state without releasing memory.
 *
 * Clears the head pointer and the size counter only. Any nodes already
 * present become unreachable; call kbdtable_list_free() first when the
 * list may be populated.
 *
 * @warning Unlike kbdtype_list_init(), this function does not free the
 *          existing entries and leaks them when the list is non-empty.
 */
void kbdtable_list_init(void);

/*!
 * @brief Inserts a new keyboard table entry at the head of the list.
 *
 * Allocates a KbdTableEntry with malloc() and copies each supplied near
 * string into far memory. The @p dll and @p description arguments are
 * optional: NULL or empty values leave the corresponding field NULL.
 * A NULL @p name or a failed node allocation aborts the call silently.
 *
 * @param[in] name        Table key, or NULL to reject the entry.
 * @param[in] dll         DLL filename with optional disk prefix, or NULL.
 * @param[in] description Human-readable layout name, or NULL.
 * @note Insertion at the head reverses the INF order. SETUP.INF requires
 *       alphabetical order by description for the Control Panel
 *       International dialog, so the resulting order does not match it.
 */
void kbdtable_list_add(const char* name, const char* dll, const char* description);

/*!
 * @brief Searches the list for a table whose key matches @p name.
 *
 * Performs a linear scan comparing each far-allocated key with _fstrcmp().
 *
 * @param[in] name Table key to search for.
 * @return Pointer to the matching KbdTableEntry, or NULL when absent.
 * @retval NULL No entry with the given key was found in the list.
 */
KbdTableEntry* kbdtable_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int kbdtable_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL name, dll and
 * description, then free() on the node itself. Resets the head pointer
 * and the size counter. Safe to call on an already-empty list.
 */
void kbdtable_list_free(void);

/*!
@brief Returns the keyboard table entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching KbdTableEntry, or NULL when out of range.
@retval NULL The index is negative or >= kbdtable_list_count().
*/
KbdTableEntry *kbdtable_list_get(int index);

#endif
