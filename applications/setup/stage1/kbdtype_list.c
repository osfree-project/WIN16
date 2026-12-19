/*!
 * @file kbdtype_list.c
 * @brief Implementation of the physical keyboard type registry used during
 *        Stage 1 Setup to resolve the kbd_type field of a machine entry
 *        into a [keyboard.tables] reference.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <malloc.h>
#include "kbdtype_list.h"
#include "log.h"

/*!
 * @brief Head pointer of the global keyboard type linked list.
 *
 * NULL when the list is empty or has been freed. Managed exclusively by
 * kbdtype_list_add() and kbdtype_list_free().
 */
static KbdTypeEntry* kbdtype_list_head = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by kbdtype_list_add() and reset by kbdtype_list_free().
 */
static int kbdtype_list_size = 0;

/*!
 * @brief Resets the type list to an empty state, releasing all entries.
 *
 * Delegates to kbdtype_list_free(), so existing nodes and their far
 * strings are released. Safe to call on an already-empty list.
 */
void kbdtype_list_init(void) {
    kbdtype_list_free();
}

/*!
 * @brief Inserts a new keyboard type entry at the head of the list.
 *
 * Allocates a KbdTypeEntry with malloc(), zeroes it, then copies each
 * supplied near string into far memory via _fmalloc()/_fstrcpy(). A NULL
 * @p name rejects the entry; a failed node allocation is logged and
 * aborts the call. Failed string allocations leave that field NULL
 * without aborting the entry. The new node is linked in front of the
 * current head and the size counter is incremented.
 *
 * @param[in] name        Type key, or NULL to reject the entry.
 * @param[in] description Human-readable keyboard description, or NULL.
 * @param[in] dll         Reference to a [keyboard.tables] key, or NULL.
 * @note Insertion at the head reverses the INF order. An empty @p dll
 *       string is allocated as a one-byte buffer rather than left NULL.
 */
void kbdtype_list_add(const char* name, const char* description, const char* dll) {
    KbdTypeEntry* new_entry;
    unsigned int name_len, desc_len, dll_len;

    if (!name) return;

    new_entry = (KbdTypeEntry*)malloc(sizeof(KbdTypeEntry));
    if (!new_entry) {
        log_message("kbdtype_list_add: Memory allocation failed for new entry");
        return;
    }

    memset(new_entry, 0, sizeof(KbdTypeEntry));

    /* Allocate and copy name */
    name_len = strlen(name);
    new_entry->name = (char far*)_fmalloc(name_len + 1);
    if (new_entry->name) {
        _fstrcpy(new_entry->name, name);
    }

    /* Allocate and copy description */
    if (description) {
        desc_len = strlen(description);
        new_entry->description = (char far*)_fmalloc(desc_len + 1);
        if (new_entry->description) {
            _fstrcpy(new_entry->description, description);
        }
    }

    /* Allocate and copy DLL */
    if (dll) {
        dll_len = strlen(dll);
        new_entry->dll = (char far*)_fmalloc(dll_len + 1);
        if (new_entry->dll) {
            _fstrcpy(new_entry->dll, dll);
        }
    }

    /* Add to list */
    new_entry->next = kbdtype_list_head;
    kbdtype_list_head = new_entry;
    kbdtype_list_size++;

    log_message("kbdtype_list_add: Added keyboard type '%s'", name);
}

/*!
 * @brief Searches the list for a type whose key matches @p name.
 *
 * Performs a linear scan comparing each far-allocated key with _fstrcmp().
 * Nodes with a NULL key are skipped.
 *
 * @param[in] name Type key to search for.
 * @return Pointer to the matching KbdTypeEntry, or NULL when absent.
 * @retval NULL No entry with the given key was found in the list.
 */
KbdTypeEntry* kbdtype_list_find(const char* name) {
    KbdTypeEntry* current = kbdtype_list_head;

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
int kbdtype_list_count(void) {
    return kbdtype_list_size;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL name, description and
 * dll, then free() on the node itself. Resets the head pointer and the
 * size counter and logs the operation. Safe on an already-empty list.
 */
void kbdtype_list_free(void) {
    KbdTypeEntry* current = kbdtype_list_head;
    KbdTypeEntry* next;

    while (current) {
        next = current->next;
        if (current->name) _ffree(current->name);
        if (current->description) _ffree(current->description);
        if (current->dll) _ffree(current->dll);
        free(current);
        current = next;
    }
    kbdtype_list_head = NULL;
    kbdtype_list_size = 0;

    log_message("kbdtype_list_free: Keyboard type list cleared");
}

/*!
@brief Returns the keyboard type entry at position @p index (zero-based).
Walks the list from the head. The returned pointer refers to a node
owned by the list; the caller must not free it.
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching KbdTypeEntry, or NULL when the index
    is out of range.
@retval NULL The index is negative or >= kbdtype_list_count().
*/
KbdTypeEntry *kbdtype_list_get(int index) {
    KbdTypeEntry *current = kbdtype_list_head;
    int i;

    if (index < 0 || index >= kbdtype_list_size) {
        return NULL;
    }
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }
    return current;
}
