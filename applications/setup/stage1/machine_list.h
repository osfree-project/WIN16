/*!
 * @file machine_list.h
 * @brief In-memory registry of machine (computer type) entries parsed
 *        from the [machine] section of SETUP.INF.
 *
 * Each MachineEntry captures a complete machine configuration: its
 * human-readable description, symbolic machine ID, and the driver
 * filenames used during installation (system, keyboard, mouse, display,
 * sound, communications, plus optional HIMEM switches, EBIOS flags,
 * and up to ten cookie values). The list is populated by
 * parse_machine_section() and consumed by the machine-selection UI
 * and the per-machine file-copy phase.
 */
#ifndef MACHINE_LIST_H
#define MACHINE_LIST_H

/*!
 * @brief One machine (computer type) configuration record.
 *
 * All string fields are allocated in far memory via _fmalloc() and must
 * be released with _ffree() by machine_list_clear(). The @c cookies
 * array holds up to 10 optional extension values; @c cookie_count
 * tracks how many entries are actually populated.
 */
typedef struct {
    /*! @brief Far-allocated human-readable description shown in the UI. */
    char far *description;
    /*! @brief Far-allocated symbolic machine ID (e.g. "txtsetup.oem" key). */
    char far *machine_id;
    /*! @brief Far-allocated system driver filename (e.g. "system.drv"). */
    char far *system_drv;
    /*! @brief Far-allocated keyboard driver filename. */
    char far *kbd_drv;
    /*! @brief Far-allocated keyboard type identifier. */
    char far *kbd_type;
    /*! @brief Far-allocated mouse driver filename. */
    char far *mouse_drv;
    /*! @brief Far-allocated display driver filename. */
    char far *disp_drv;
    /*! @brief Far-allocated sound driver filename, or NULL when absent. */
    char far *sound_drv;
    /*! @brief Far-allocated communications driver filename, or NULL when absent. */
    char far *comm_drv;
    /*! @brief Far-allocated HIMEM.SYS switch string, or NULL when absent. */
    char far *himem_switch;
    /*! @brief Far-allocated EBIOS flag string, or NULL when absent. */
    char far *ebios;
    /*! @brief Array of up to 10 far-allocated cookie extension strings. */
    char far *cookies[10];
    /*! @brief Number of populated entries in the @c cookies array. */
    int cookie_count;
} MachineEntry;

/*!
 * @brief Singly-linked list node wrapping one MachineEntry.
 *
 * Nodes are appended by machine_list_add() and walked by
 * machine_list_get() / machine_list_clear(). The MachineEntry is stored
 * by value so its lifetime matches the node's.
 */
typedef struct MachineListNode {
    /*! @brief Embedded machine configuration record. */
    MachineEntry entry;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct MachineListNode *next;
} MachineListNode;

/* Machine list operations */

/*!
 * @brief Resets the machine list to an empty state.
 *
 * Sets the head and tail pointers to NULL and the size counter to zero.
 * Does not release any previously-allocated memory; call
 * machine_list_clear() first when the list may contain entries.
 */
void machine_list_init(void);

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
void machine_list_add(const MachineEntry *entry);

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
MachineEntry* machine_list_get(int index);

/*!
 * @brief Returns the number of entries currently stored in the list.
 *
 * @return Non-negative entry count.
 */
int machine_list_count(void);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Walks the list, calling _ffree() on every non-NULL field of each
 * embedded MachineEntry (including populated elements of @c cookies)
 * and free() on the node itself. Resets the head and tail pointers to
 * NULL and the size counter to zero on exit. Safe to call on an
 * already-empty list.
 */
void machine_list_free(void);

/*!
 * @brief Searches the list for a machine whose ID matches @p id.
 *
 * @param[in] id Machine ID string to search for (e.g. "1", "10").
 * @return Zero-based index of the matching entry, or -1 when absent.
 * @retval -1 No entry with the given ID was found in the list.
 */
int machine_list_find_by_id(const char* id);

#endif
