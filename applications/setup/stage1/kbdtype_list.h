/*!
 * @file kbdtype_list.h
 * @brief In-memory registry of physical keyboard types parsed from the
 *        [keyboard.types] section of SETUP.INF.
 *
 * Each node maps a type key (t4s0enha, t2s1oliv, ...) to its description
 * and a reference to a [keyboard.tables] entry. The machine configuration
 * selects a type through its kbd_type field.
 */
#ifndef KBDTYPE_LIST_H
#define KBDTYPE_LIST_H

/*!
 * @brief Singly-linked list node describing one physical keyboard type.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by kbdtype_list_free().
 */
typedef struct KbdTypeEntry {
    /*! @brief Far-allocated type key, as written before '=' in the INF. */
    char far *name;
    /*! @brief Far-allocated human-readable keyboard description, or NULL. */
    char far *description;
    /*! @brief Far-allocated reference to a [keyboard.tables] key, or NULL.
     *  @note Despite its name this field holds a table key such as "nodll"
     *        or "usadll", not a DLL filename. Resolve it with
     *        kbdtable_list_find() to obtain the actual driver file. */
    char far *dll;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct KbdTypeEntry *next;
} KbdTypeEntry;

/* Keyboard type list operations */

/*!
 * @brief Resets the type list to an empty state, releasing all entries.
 *
 * Delegates to kbdtype_list_free(), so existing nodes and their far
 * strings are released. Safe to call on an already-empty list.
 */
void kbdtype_list_init(void);

/*!
 * @brief Inserts a new keyboard type entry at the head of the list.
 *
 * Allocates a KbdTypeEntry with malloc(), zeroes it, then copies each
 * supplied near string into far memory. A NULL @p name rejects the entry;
 * a failed node allocation is logged and aborts the call. The
 * @p description and @p dll arguments are optional and leave the
 * corresponding field NULL when NULL.
 *
 * @param[in] name        Type key, or NULL to reject the entry.
 * @param[in] description Human-readable keyboard description, or NULL.
 * @param[in] dll         Reference to a [keyboard.tables] key, or NULL.
 * @note Insertion at the head reverses the order in which the entries
 *       appear in SETUP.INF.
 */
void kbdtype_list_add(const char* name, const char* description, const char* dll);

/*!
 * @brief Searches the list for a type whose key matches @p name.
 *
 * Performs a linear scan comparing each far-allocated key with _fstrcmp().
 *
 * @param[in] name Type key to search for.
 * @return Pointer to the matching KbdTypeEntry, or NULL when absent.
 * @retval NULL No entry with the given key was found in the list.
 */
KbdTypeEntry* kbdtype_list_find(const char* name);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int kbdtype_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL name, description and
 * dll, then free() on the node itself. Resets the head pointer and the
 * size counter and logs the operation. Safe on an already-empty list.
 */
void kbdtype_list_free(void);

/*!
@brief Returns the keyboard type entry at position @p index (zero-based).
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching KbdTypeEntry, or NULL when out of range.
@retval NULL The index is negative or >= kbdtype_list_count().
*/
KbdTypeEntry *kbdtype_list_get(int index);

#endif
