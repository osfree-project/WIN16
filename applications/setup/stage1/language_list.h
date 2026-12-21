/*!
 * @file language_list.h
 * @brief In-memory registry of language entries parsed from the [language]
 *        section of SETUP.INF.
 *
 * Each node describes one language configuration, storing its symbolic
 * code, associated DLL filename, and human-readable description. The list
 * is populated by parse_language_section() and consumed by the UI and
 * configuration-writing phases.
 */
#ifndef LANGUAGE_LIST_H
#define LANGUAGE_LIST_H

/*!
 * @brief Singly-linked list node describing one language entry.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by language_list_clear(). The @c dll and
 * @c description fields may be NULL when the corresponding INF field
 * was absent or empty.
 */
typedef struct LanguageEntry {
    /*! @brief Far-allocated symbolic language code (key before '='). */
    char far *name;
    /*! @brief Far-allocated language DLL filename, or NULL. */
    char far *dll;
    /*! @brief Far-allocated human-readable description of the language, or NULL. */
    char far *description;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct LanguageEntry *next;
} LanguageEntry;

/* Language list operations */

/*!
 * @brief Resets the language list to an empty state.
 *
 * Sets the head pointer to NULL and the count to zero. Does not release
 * any previously-allocated memory; call language_list_clear() first when
 * the list may contain entries.
 */
void language_list_init(void);

/*!
 * @brief Appends a new language entry to the head of the list.
 *
 * Allocates a LanguageEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). When @p name
 * is NULL the call is silently ignored. The @p dll and @p description
 * parameters are optional and produce NULL fields when NULL or empty.
 *
 * @param[in] name        Symbolic language code, or NULL to reject.
 * @param[in] dll         Language DLL filename, or NULL/empty.
 * @param[in] description Human-readable description, or NULL/empty.
 */
void language_list_add(const char* name, const char* dll, const char* description);

/*!
 * @brief Searches the list for an entry whose name matches @p name.
 *
 * Performs a linear scan comparing each far-allocated name with
 * _fstrcmp().
 *
 * @param[in] name Symbolic language code to search for.
 * @return Pointer to the matching LanguageEntry, or NULL when absent.
 * @retval NULL No entry with the given name was found in the list.
 */
LanguageEntry* language_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int language_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field (name, dll,
 * description) and free() on the node itself. Resets the head pointer
 * to NULL and the count to zero on exit. Safe to call on an
 * already-empty list.
 */
void language_list_free(void);

/*!
@brief Returns the language entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching LanguageEntry, or NULL when out of range.
@retval NULL The index is negative or >= language_list_count().
*/
LanguageEntry *language_list_get(int index);

#endif
