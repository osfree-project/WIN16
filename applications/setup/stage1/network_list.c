/*!
 * @file network_list.c
 * @brief Implementation of the network-configuration registry used during
 *        Stage 1 Setup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "network_list.h"

/*!
 * @brief Head pointer of the global network-entry linked list.
 *
 * NULL when the list is empty or has been cleared. Managed exclusively
 * by network_list_add() and network_list_clear().
 */
static NetworkEntry *network_list_head = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by network_list_add() and reset to zero by
 * network_list_clear().
 */
static int network_list_size = 0;

/*!
 * @brief Resets the network list to an empty state.
 *
 * Sets the head pointer to NULL and the size counter to zero. Does not
 * release any previously-allocated memory; call network_list_clear()
 * first when the list may contain entries.
 */
void network_list_init(void) {
    network_list_head = NULL;
    network_list_size = 0;
}

/*!
 * @brief Appends a new network entry to the tail of the list.
 *
 * Allocates a NetworkEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). NULL arguments
 * and failed allocations produce NULL fields rather than aborting. The
 * @p vdd_array contents are deep-copied into @c vdd_list up to
 * @c MAX_VDD_COUNT entries. The new node is linked at the tail of the
 * list and the size counter is incremented.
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
                      const char* sysini_sect_name, char* vdd_array[], int vdd_count) {
    NetworkEntry *new_entry, *current;
    int i;

    new_entry = (NetworkEntry*)malloc(sizeof(NetworkEntry));
    if (!new_entry) return;

    memset(new_entry, 0, sizeof(NetworkEntry));

    /* Allocate and copy far strings for each field */
    if (name) {
        new_entry->name = (char far*)_fmalloc(strlen(name) + 1);
        if (new_entry->name) _fstrcpy(new_entry->name, name);
    }

    if (driver_file) {
        new_entry->driver_file = (char far*)_fmalloc(strlen(driver_file) + 1);
        if (new_entry->driver_file) _fstrcpy(new_entry->driver_file, driver_file);
    }

    if (description) {
        new_entry->description = (char far*)_fmalloc(strlen(description) + 1);
        if (new_entry->description) _fstrcpy(new_entry->description, description);
    }

    if (help_file) {
        new_entry->help_file = (char far*)_fmalloc(strlen(help_file) + 1);
        if (new_entry->help_file) _fstrcpy(new_entry->help_file, help_file);
    }

    if (opt_file) {
        new_entry->opt_file = (char far*)_fmalloc(strlen(opt_file) + 1);
        if (new_entry->opt_file) _fstrcpy(new_entry->opt_file, opt_file);
    }

    if (winini_sect_name) {
        new_entry->winini_sect_name = (char far*)_fmalloc(strlen(winini_sect_name) + 1);
        if (new_entry->winini_sect_name) _fstrcpy(new_entry->winini_sect_name, winini_sect_name);
    }

    if (sysini_sect_name) {
        new_entry->sysini_sect_name = (char far*)_fmalloc(strlen(sysini_sect_name) + 1);
        if (new_entry->sysini_sect_name) _fstrcpy(new_entry->sysini_sect_name, sysini_sect_name);
    }

    /* Copy VDD drivers from array */
    new_entry->vdd_count = 0;
    if (vdd_array && vdd_count > 0) {
        for (i = 0; i < vdd_count && i < MAX_VDD_COUNT; i++) {
            if (vdd_array[i] && vdd_array[i][0] != '\0') {
                new_entry->vdd_list[i] = (char far*)_fmalloc(strlen(vdd_array[i]) + 1);
                if (new_entry->vdd_list[i]) {
                    _fstrcpy(new_entry->vdd_list[i], vdd_array[i]);
                    new_entry->vdd_count++;
                }
            }
        }
    }

    new_entry->next = NULL;

    if (network_list_head == NULL) {
        network_list_head = new_entry;
    } else {
        current = network_list_head;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = new_entry;
    }

    network_list_size++;
}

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
NetworkEntry* network_list_find(const char* name) {
    NetworkEntry *current = network_list_head;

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
int network_list_count(void) {
    return network_list_size;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field (including
 * every populated element of @c vdd_list) and free() on the node itself.
 * Resets the head pointer to NULL and the size counter to zero on exit.
 * Safe to call on an already-empty list.
 */
void network_list_free(void) {
    NetworkEntry *current = network_list_head;
    NetworkEntry *next;
    int i;

    while (current != NULL) {
        next = current->next;

        if (current->name) _ffree(current->name);
        if (current->driver_file) _ffree(current->driver_file);
        if (current->description) _ffree(current->description);
        if (current->help_file) _ffree(current->help_file);
        if (current->opt_file) _ffree(current->opt_file);
        if (current->winini_sect_name) _ffree(current->winini_sect_name);
        if (current->sysini_sect_name) _ffree(current->sysini_sect_name);

        /* Free VDD drivers */
        for (i = 0; i < current->vdd_count; i++) {
            if (current->vdd_list[i]) _ffree(current->vdd_list[i]);
        }

        free(current);
        current = next;
    }

    network_list_head = NULL;
    network_list_size = 0;
}

/*!
@brief Returns the network entry at position @p index (zero-based).
Walks the list from the head. The returned pointer refers to a node
owned by the list; the caller must not free it.
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching NetworkEntry, or NULL when the index
    is out of range.
@retval NULL The index is negative or >= network_list_count().
*/
NetworkEntry *network_list_get(int index) {
    NetworkEntry *current = network_list_head;
    int i;

    if (index < 0 || index >= network_list_size) {
        return NULL;
    }
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }
    return current;
}
