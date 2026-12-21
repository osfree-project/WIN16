/*!
 * @file language_list.c
 * @brief Implementation of the language registry used during Stage 1
 *        Setup to track the language configurations parsed from the
 *        [language] section of SETUP.INF.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "language_list.h"

/*!
 * @brief Head pointer of the global language-entry linked list.
 *
 * NULL when the list is empty or has been cleared. Managed exclusively
 * by language_list_add() and language_list_clear().
 */
static LanguageEntry *language_head = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by language_list_add() and reset to zero by
 * language_list_clear().
 */
static int language_count = 0;

/*!
 * @brief Resets the language list to an empty state.
 *
 * Sets the head pointer to NULL and the count to zero. Does not release
 * any previously-allocated memory; call language_list_clear() first when
 * the list may contain entries.
 */
void language_list_init(void) {
    language_head = NULL;
    language_count = 0;
}

/*!
 * @brief Appends a new language entry to the head of the list.
 *
 * Allocates a LanguageEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). When @p name
 * is NULL the call is silently ignored. The @p dll and @p description
 * parameters are optional and produce NULL fields when NULL or empty.
 * The new node is linked at the head of the list and the count is
 * incremented.
 *
 * @param[in] name        Symbolic language code, or NULL to reject.
 * @param[in] dll         Language DLL filename, or NULL/empty.
 * @param[in] description Human-readable description, or NULL/empty.
 */
void language_list_add(const char* name, const char* dll, const char* description) {
    LanguageEntry *new_entry;
    unsigned int name_len, dll_len, desc_len;

    if (!name) return;

    new_entry = (LanguageEntry*)malloc(sizeof(LanguageEntry));
    if (!new_entry) return;

    memset(new_entry, 0, sizeof(LanguageEntry));

    /* Allocate and copy name */
    name_len = strlen(name);
    new_entry->name = (char far*)_fmalloc(name_len + 1);
    if (new_entry->name) {
        _fstrcpy(new_entry->name, name);
    }

    /* Allocate and copy DLL if provided */
    if (dll && dll[0] != '\0') {
        dll_len = strlen(dll);
        new_entry->dll = (char far*)_fmalloc(dll_len + 1);
        if (new_entry->dll) {
            _fstrcpy(new_entry->dll, dll);
        }
    }

    /* Allocate and copy description if provided */
    if (description && description[0] != '\0') {
        desc_len = strlen(description);
        new_entry->description = (char far*)_fmalloc(desc_len + 1);
        if (new_entry->description) {
            _fstrcpy(new_entry->description, description);
        }
    }

    /* Add to list */
    new_entry->next = language_head;
    language_head = new_entry;
    language_count++;
}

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
LanguageEntry* language_list_find(const char* name) {
    LanguageEntry *current = language_head;

    while (current != NULL) {
        if (current->name && _fstrcmp(current->name, name) == 0) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int language_list_count(void) {
    return language_count;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field (name, dll,
 * description) and free() on the node itself. Resets the head pointer
 * to NULL and the count to zero on exit. Safe to call on an
 * already-empty list.
 */
void language_list_free(void) {
    LanguageEntry *current = language_head;
    LanguageEntry *next;

    while (current != NULL) {
        next = current->next;

        if (current->name) _ffree(current->name);
        if (current->dll) _ffree(current->dll);
        if (current->description) _ffree(current->description);

        free(current);
        current = next;
    }

    language_head = NULL;
    language_count = 0;
}


/*!
@brief Returns the language entry at position @p index (zero-based).
Walks the list from the head. The returned pointer refers to a node
owned by the list; the caller must not free it.
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching LanguageEntry, or NULL when the index
    is out of range.
@retval NULL The index is negative or >= language_list_count().
*/
LanguageEntry *language_list_get(int index) {
    LanguageEntry *current = language_head;
    int i;

    if (index < 0 || index >= language_count) {
        return NULL;
    }
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }
    return current;
}
