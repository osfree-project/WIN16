/*!
 * @file mouse_list.c
 * @brief Implementation of the pointing-device registry used during
 *        Stage 1 Setup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <malloc.h>
#include "mouse_list.h"
#include "log.h"

/*!
 * @brief Head pointer of the global mouse-entry linked list.
 *
 * NULL when the list is empty or has been cleared. Managed exclusively
 * by mouse_list_add() and mouse_list_free().
 */
static MouseEntry *mouse_list_head = NULL;

/*!
 * @brief Cached number of entries currently stored in the list.
 *
 * Incremented by mouse_list_add() and reset to zero by mouse_list_free().
 */
static int mouse_list_count_value = 0;

/*!
 * @brief Resets the mouse list to an empty state.
 *
 * Delegates to mouse_list_free() to release all existing nodes and
 * their far-allocated strings. Safe to call on an already-empty list.
 */
void mouse_list_init(void) {
    mouse_list_free();
}

/*!
 * @brief Appends a new mouse entry to the tail of the list.
 *
 * Allocates a MouseEntry node with malloc() and copies each supplied
 * near string into far memory via _fmalloc()/_fstrcpy(). When any of
 * @p name, @p driver_file, or @p description is NULL the call is
 * silently ignored and an error is logged. The @p vmd and @p dos_driver
 * parameters are optional and produce NULL fields when NULL or empty.
 * The new node is linked at the tail of the list and the count is
 * incremented.
 *
 * @param[in] name        Symbolic mouse name, or NULL to reject.
 * @param[in] driver_file Mouse driver filename, or NULL to reject.
 * @param[in] description Human-readable description, or NULL to reject.
 * @param[in] vmd         VMD filename, or NULL/empty for no VMD.
 * @param[in] dos_driver  DOS-mode driver filename, or NULL/empty.
 */
void mouse_list_add(const char* name, const char* driver_file, const char* description,
                    const char* vmd, const char* dos_driver) {
    MouseEntry *new_entry, *current;

    if (!name || !driver_file || !description) {
        log_message("mouse_list_add: ERROR - null parameters");
        return;
    }

    new_entry = (MouseEntry*)malloc(sizeof(MouseEntry));
    if (!new_entry) {
        log_message("mouse_list_add: ERROR - memory allocation failed");
        return;
    }

    /* Initialize the new entry */
    memset(new_entry, 0, sizeof(MouseEntry));

    /* Allocate far memory for strings and copy data */
    new_entry->name = (char far*)_fmalloc(strlen(name) + 1);
    if (new_entry->name) {
        _fstrcpy(new_entry->name, name);
    }

    new_entry->driver_file = (char far*)_fmalloc(strlen(driver_file) + 1);
    if (new_entry->driver_file) {
        _fstrcpy(new_entry->driver_file, driver_file);
    }

    new_entry->description = (char far*)_fmalloc(strlen(description) + 1);
    if (new_entry->description) {
        _fstrcpy(new_entry->description, description);
    }

    if (vmd && vmd[0] != '\0') {
        new_entry->vmd = (char far*)_fmalloc(strlen(vmd) + 1);
        if (new_entry->vmd) {
            _fstrcpy(new_entry->vmd, vmd);
        }
    } else {
        new_entry->vmd = NULL;
    }

    if (dos_driver && dos_driver[0] != '\0') {
        new_entry->dos_driver = (char far*)_fmalloc(strlen(dos_driver) + 1);
        if (new_entry->dos_driver) {
            _fstrcpy(new_entry->dos_driver, dos_driver);
        }
    } else {
        new_entry->dos_driver = NULL;
    }

    new_entry->next = NULL;

    /* Add to the end of the list */
    if (!mouse_list_head) {
        mouse_list_head = new_entry;
    } else {
        current = mouse_list_head;
        while (current->next) {
            current = current->next;
        }
        current->next = new_entry;
    }

    mouse_list_count_value++;

    log_message("mouse_list_add: Added mouse '%s' - driver: '%s', desc: '%s', vmd: '%s', dos: '%s'",
                name, driver_file, description, vmd ? vmd : "NULL", dos_driver ? dos_driver : "NULL");
}

/*!
 * @brief Searches the list for an entry whose name matches @p name.
 *
 * Performs a linear scan comparing each far-allocated name with
 * _fstrcmp(). Returns NULL immediately when @p name is NULL.
 *
 * @param[in] name Symbolic mouse name to search for.
 * @return Pointer to the matching MouseEntry, or NULL when absent.
 * @retval NULL The @p name argument is NULL or no matching entry exists.
 */
MouseEntry* mouse_list_find(const char* name) {
    MouseEntry *current = mouse_list_head;

    if (!name) return NULL;

    while (current) {
        if (current->name && _fstrcmp(current->name, (const char far *)name) == 0) {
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
int mouse_list_count(void) {
    return mouse_list_count_value;
}

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on each non-NULL field (name,
 * driver_file, description, vmd, dos_driver) and free() on the node
 * itself. Resets the head pointer to NULL and the count to zero on
 * exit. Safe to call on an already-empty list.
 */
void mouse_list_free(void) {
    MouseEntry *current = mouse_list_head;
    MouseEntry *next;

    while (current) {
        next = current->next;

        /* Free all far strings */
        if (current->name) _ffree(current->name);
        if (current->driver_file) _ffree(current->driver_file);
        if (current->description) _ffree(current->description);
        if (current->vmd) _ffree(current->vmd);
        if (current->dos_driver) _ffree(current->dos_driver);

        free(current);
        current = next;
    }

    mouse_list_head = NULL;
    mouse_list_count_value = 0;

    log_message("mouse_list_free: Mouse list cleared");
}

/*!
@brief Returns the mouse entry at position @p index (zero-based).
Walks the list from the head. The returned pointer refers to a node
owned by the list; the caller must not free it.
@param[in] index Zero-based position of the desired entry.
@return Pointer to the matching MouseEntry, or NULL when the index
    is out of range.
@retval NULL The index is negative or >= mouse_list_count().
*/
MouseEntry *mouse_list_get(int index) {
    MouseEntry *current = mouse_list_head;
    int i;

    if (index < 0 || index >= mouse_list_count_value) {
        return NULL;
    }
    for (i = 0; i < index && current != NULL; i++) {
        current = current->next;
    }
    return current;
}
