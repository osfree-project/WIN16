/*!
 * @file machine_list.c
 * @brief Implementation of the machine-configuration registry used
 *        during Stage 1 Setup to track the computer types parsed from
 *        the [machine] section of SETUP.INF.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "machine_list.h"
#include "log.h"

/*!
 * @brief Head pointer of the global machine-entry linked list.
 *
 * NULL when the list is empty or has been cleared. Managed exclusively
 * by machine_list_add() and machine_list_clear().
 */
static MachineListNode *machine_list_head = NULL;

/*!
 * @brief Tail pointer of the global machine-entry linked list.
 *
 * Maintained so machine_list_add() can append in O(1) time without a
 * full traversal. Reset to NULL by machine_list_clear().
 */
static MachineListNode *machine_list_tail = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by machine_list_add() and reset to zero by
 * machine_list_clear().
 */
static int machine_list_size = 0;

/*!
 * @brief Resets the machine list to an empty state.
 *
 * Sets the head and tail pointers to NULL and the size counter to zero.
 * Does not release any previously-allocated memory; call
 * machine_list_clear() first when the list may contain entries.
 */
void machine_list_init(void) {
    machine_list_head = NULL;
    machine_list_tail = NULL;
    machine_list_size = 0;
    log_message("machine_list: Initialized empty machine list");
}

/*!
 * @brief Appends a copy of @p entry to the tail of the list.
 *
 * Allocates a new MachineListNode with malloc() and shallow-copies the
 * supplied MachineEntry into it. The far-string pointers are shared
 * between the caller and the list, so the caller must not free them
 * after this call; machine_list_clear() will release them. Silently
 * ignores a NULL @p entry argument or a failed allocation.
 *
 * @param[in] entry Machine configuration to append, or NULL to reject.
 */
void machine_list_add(const MachineEntry *entry) {
    MachineListNode *new_node;

    if (!entry) {
        log_message("machine_list: ERROR - null entry");
        return;
    }

    new_node = (MachineListNode*)malloc(sizeof(MachineListNode));
    if (!new_node) {
        log_message("machine_list: ERROR - memory allocation failed");
        return;
    }

    /* Copy the entry */
    memcpy(&new_node->entry, entry, sizeof(MachineEntry));
    new_node->next = NULL;

    /* Add to list */
    if (!machine_list_head) {
        machine_list_head = new_node;
        machine_list_tail = new_node;
    } else {
        machine_list_tail->next = new_node;
        machine_list_tail = new_node;
    }

    machine_list_size++;

    log_message("machine_list: Added machine entry '%Fs', total count: %d",
                entry->description ? entry->description : "NULL", machine_list_size);
}

/*!
 * @brief Returns the entry at position @p index (zero-based).
 *
 * Walks the list from the head. Returns NULL when @p index is out of
 * range (negative or greater than or equal to the current size).
 *
 * @param[in] index Zero-based position of the desired entry.
 * @return Pointer to the MachineEntry stored in the matching node, or
 *         NULL when the index is out of range.
 * @retval NULL The index is negative or >= machine_list_count().
 */
MachineEntry* machine_list_get(int index) {
    MachineListNode *current;
    int i;

    if (index < 0 || index >= machine_list_size) {
        return NULL;
    }

    current = machine_list_head;
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }

    return current ? &current->entry : NULL;
}

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int machine_list_count(void) {
    return machine_list_size;
}

/*!
 * @brief Releases every far-allocated string inside a MachineEntry.
 *
 * Calls _ffree() on every non-NULL field of @p entry (description,
 * machine_id, the nine driver/switch fields, and every populated
 * element of @c cookies) and resets @c cookie_count to zero. Does not
 * free @p entry itself; that is the caller's responsibility.
 *
 * @param[in,out] entry MachineEntry whose far strings will be released.
 */
static void free_machine_entry(MachineEntry* entry) {
    int i;

    if (entry->description) _ffree(entry->description);
    if (entry->machine_id) _ffree(entry->machine_id);
    if (entry->system_drv) _ffree(entry->system_drv);
    if (entry->kbd_drv) _ffree(entry->kbd_drv);
    if (entry->kbd_type) _ffree(entry->kbd_type);
    if (entry->mouse_drv) _ffree(entry->mouse_drv);
    if (entry->disp_drv) _ffree(entry->disp_drv);
    if (entry->sound_drv) _ffree(entry->sound_drv);
    if (entry->comm_drv) _ffree(entry->comm_drv);
    if (entry->himem_switch) _ffree(entry->himem_switch);
    if (entry->ebios) _ffree(entry->ebios);

    for (i = 0; i < entry->cookie_count; i++) {
        if (entry->cookies[i]) _ffree(entry->cookies[i]);
    }
    entry->cookie_count = 0;
}

/*!
 * @brief Searches the list for a machine whose machine_id matches @p id.
 *
 * Performs a linear scan comparing each far-allocated machine_id with
 * _fstrcmp(). Returns the zero-based index when found, or -1 when absent.
 *
 * @param[in] id Machine ID string to search for (e.g. "1", "10").
 * @return Zero-based index of the matching entry, or -1 when absent.
 * @retval -1 No entry with the given ID was found in the list.
 */
int machine_list_find_by_id(const char* id) {
    MachineListNode *current = machine_list_head;
    int index = 0;
    char near_id[100];
    unsigned int len;

    if (!id) return -1;

    while (current) {
        if (current->entry.machine_id) {
            /* Convert far string to near for comparison */
            len = _fstrlen(current->entry.machine_id);
            if (len >= sizeof(near_id)) len = sizeof(near_id) - 1;
            _fstrncpy(near_id, current->entry.machine_id, len);
            near_id[len] = '\0';

            if (strcmp(near_id, id) == 0) {
                return index;
            }
        }
        current = current->next;
        index++;
    }
    return -1;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling free_machine_entry() on each embedded entry
 * and free() on the node itself. Resets the head and tail pointers to
 * NULL and the size counter to zero on exit. Safe to call on an
 * already-empty list.
 */
void machine_list_free(void) {
    MachineListNode *current, *next;

    current = machine_list_head;
    while (current != NULL) {
        next = current->next;
        free_machine_entry(&current->entry);
        free(current);
        current = next;
    }

    machine_list_head = NULL;
    machine_list_tail = NULL;
    machine_list_size = 0;

    log_message("machine_list: Cleared all machine entries");
}

