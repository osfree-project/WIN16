/*!
 * @file kbdtable_list.c
 * @brief Implementation of the keyboard layout table registry used during
 *        Stage 1 Setup to resolve [keyboard.types] references and the
 *        default layout named by [data].defkeydll.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "kbdtable_list.h"

/*!
 * @brief Head pointer of the global keyboard table linked list.
 *
 * NULL when the list is empty or has been freed. Managed exclusively by
 * kbdtable_list_add(), kbdtable_list_init() and kbdtable_list_free().
 */
static KbdTableEntry *kbdtable_list_head = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by kbdtable_list_add() and reset by kbdtable_list_init()
 * and kbdtable_list_free().
 */
static int kbdtable_list_size = 0;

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
void kbdtable_list_init(void) {
    kbdtable_list_head = NULL;
    kbdtable_list_size = 0;
}

/*!
 * @brief Inserts a new keyboard table entry at the head of the list.
 *
 * Allocates a KbdTableEntry with malloc(), zeroes it, then copies each
 * supplied near string into far memory via _fmalloc()/_fstrcpy(). The
 * @p dll and @p description arguments are optional: NULL or empty values
 * leave the corresponding field NULL. A NULL @p name or a failed node
 * allocation aborts the call silently. Failed string allocations leave
 * that field NULL without aborting the entry.
 *
 * @param[in] name        Table key, or NULL to reject the entry.
 * @param[in] dll         DLL filename with optional disk prefix, or NULL.
 * @param[in] description Human-readable layout name, or NULL.
 * @note Insertion at the head reverses the INF order, which SETUP.INF
 *       requires to be alphabetical by description.
 */
void kbdtable_list_add(const char* name, const char* dll, const char* description) {
    KbdTableEntry *new_entry;
    unsigned int name_len, dll_len, desc_len;

    if (!name) return;

    new_entry = (KbdTableEntry*)malloc(sizeof(KbdTableEntry));
    if (!new_entry) return;

    memset(new_entry, 0, sizeof(KbdTableEntry));

    /* Allocate and copy name */
    name_len = strlen(name);
    new_entry->name = (char far*)_fmalloc(name_len + 1);
    if (new_entry->name) {
        _fstrcpy(new_entry->name, name);
    }

    /* Allocate and copy DLL if present */
    if (dll && dll[0] != '\0') {
        dll_len = strlen(dll);
        new_entry->dll = (char far*)_fmalloc(dll_len + 1);
        if (new_entry->dll) {
            _fstrcpy(new_entry->dll, dll);
        }
    }

    /* Allocate and copy description if present */
    if (description && description[0] != '\0') {
        desc_len = strlen(description);
        new_entry->description = (char far*)_fmalloc(desc_len + 1);
        if (new_entry->description) {
            _fstrcpy(new_entry->description, description);
        }
    }

    /* Add to linked list */
    new_entry->next = kbdtable_list_head;
    kbdtable_list_head = new_entry;
    kbdtable_list_size++;
}

/*!
 * @brief Searches the list for a table whose key matches @p name.
 *
 * Performs a linear scan comparing each far-allocated key with _fstrcmp().
 * Nodes with a NULL key are skipped.
 *
 * @param[in] name Table key to search for.
 * @return Pointer to the matching KbdTableEntry, or NULL when absent.
 * @retval NULL No entry with the given key was found in the list.
 */
KbdTableEntry* kbdtable_list_find(const char* name) {
    KbdTableEntry *current = kbdtable_list_head;

    while (current) {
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
int kbdtable_list_count(void) {
    return kbdtable_list_size;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL name, dll and
 * description, then free() on the node itself. Resets the head pointer
 * and the size counter. Safe to call on an already-empty list.
 */
void kbdtable_list_free(void) {
    KbdTableEntry *current = kbdtable_list_head;
    KbdTableEntry *next;

    while (current) {
        next = current->next;
        if (current->name) _ffree(current->name);
        if (current->dll) _ffree(current->dll);
        if (current->description) _ffree(current->description);
        free(current);
        current = next;
    }
    kbdtable_list_head = NULL;
    kbdtable_list_size = 0;
}

/*!
@brief Returns the keyboard table entry at position @p index (zero-based).
Walks the list from the head. The returned pointer refers to a node
owned by the list; the caller must not free it.
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching KbdTableEntry, or NULL when the index
    is out of range.
@retval NULL The index is negative or >= kbdtable_list_count().
*/
KbdTableEntry *kbdtable_list_get(int index) {
    KbdTableEntry *current = kbdtable_list_head;
    int i;

    if (index < 0 || index >= kbdtable_list_size) {
        return NULL;
    }
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }
    return current;
}
