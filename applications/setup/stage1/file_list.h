/*!
 * @file file_list.h
 * @brief In-memory registry of file-copy entries built from SETUP.INF
 *        file-copy sections during Stage 1 Setup.
 *
 * Each node describes a single file to be copied, holding its source
 * disk character (or -1 for a full-path source), source filename,
 * destination directory, and destination filename. The list is populated
 * by add_section_files() and consumed by the copy phase.
 */
#ifndef FILE_LIST_H
#define FILE_LIST_H

/*!
 * @brief Singly-linked list node describing one file-copy operation.
 *
 * All string fields are allocated in near heap via malloc() and must
 * be released with free() by file_list_free_all() or
 * file_list_free_entries().
 */
typedef struct FileCopyEntry {
    /*! @brief Source disk character ('1'..'9'), or -1 when source is a full path. */
    char disk;
    /*! @brief Near-allocated source filename (after disk prefix removal). */
    char *source_name;
    /*! @brief Near-allocated destination directory path. */
    char *dest_dir;
    /*! @brief Near-allocated destination filename. */
    char *dest_name;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct FileCopyEntry *next;
} FileCopyEntry;

/* File list operations */

/*!
 * @brief Appends a new file-copy entry to the tail of the master list.
 *
 * Allocates a FileCopyEntry node with malloc() and copies each supplied
 * string into freshly malloc'd buffers. When memory allocation fails
 * for any field, the partially-built node is freed and the call returns
 * without modifying the list.
 *
 * @param[in] disk        Source disk character ('1'..'9'), or -1 for a full-path source.
 * @param[in] source_name Source filename, or NULL.
 * @param[in] dest_dir    Destination directory path, or NULL.
 * @param[in] dest_name   Destination filename, or NULL.
 */
void file_list_add_entry(char disk, const char *source_name, const char *dest_dir, const char *dest_name);

/*!
 * @brief Builds a new list containing copies of every entry whose disk
 *        field matches @p disk.
 *
 * @deprecated No caller uses this anymore: with the packed single-block
 *        entries of file_list_add_entry() the deep copy both wastes the
 *        16-bit heap and its strings are no longer released by
 *        file_list_free_entries(). Use file_list_first_by_disk() /
 *        file_list_next_by_disk() instead.
 *
 * Walks the master list and deep-copies matching entries into a
 * separately-linked list. The caller owns the returned list and must
 * release it with file_list_free_entries().
 *
 * @param[in] disk Disk character to filter by.
 * @return Head of the new list, or NULL when no entries match or
 *         memory allocation fails.
 * @retval NULL No entries with the given disk character were found,
 *              or memory allocation failed for the first copy.
 */
FileCopyEntry *file_list_get_entries_by_disk(char disk);

/*!
 * @brief Zero-allocation iteration over the entries of one disk.
 *
 * Returns the first master-list entry whose disk field matches @p disk;
 * continue with file_list_next_by_disk(). Unlike
 * file_list_get_entries_by_disk() no nodes are copied, so iterating the
 * full five-disk file list cannot exhaust the heap.
 *
 * @param[in] disk Disk character to filter by.
 * @return First matching entry, or NULL when none match.
 */
FileCopyEntry *file_list_first_by_disk(char disk);

/*!
 * @brief Continues zero-allocation iteration over one disk's entries.
 *
 * @param[in] disk Disk character being iterated.
 * @param[in] prev  Last entry returned by file_list_first_by_disk() or
 *                  this function.
 * @return Next matching entry after @p prev, or NULL at the end.
 */
FileCopyEntry *file_list_next_by_disk(char disk, FileCopyEntry *prev);

/*!
 * @brief Releases every node in a file-copy entries list.
 *
 * Walks the list returned by file_list_get_entries_by_disk(), calling
 * free() on each node's source_name, dest_dir, dest_name, and the node
 * itself. Does not modify the master list.
 *
 * @param[in,out] entries Head of the entries list to free; may be NULL.
 */
void file_list_free_entries(FileCopyEntry *entries);

/*!
 * @brief Releases every node in the master file-copy list.
 *
 * Walks the master list, calling free() on each node's source_name,
 * dest_dir, dest_name, and the node itself. Resets the head pointer
 * to NULL on exit. Safe to call on an already-empty list.
 */
void file_list_free_all(void);

/* Disk management */

/*!
 * @brief Collects the distinct disk characters referenced in the
 *        master list into the caller-supplied buffer.
 *
 * Walks the list and appends each disk character that has not yet
 * been recorded, up to @p max_disks entries.
 *
 * @param[out] disks     Caller-supplied buffer to fill with unique disk characters.
 * @param[in]  max_disks Capacity of @p disks; entries beyond this limit are ignored.
 * @return Number of unique disk characters written to @p disks.
 * @retval 0 When @p disks is NULL or @p max_disks is not positive.
 */
int file_list_get_unique_disks(char *disks, int max_disks);

/* Debug functions */

/*!
 * @brief Dumps the contents of the master file-copy list to the log.
 *
 * Iterates the list and emits one log_message() call per entry,
 * showing the disk character, source name, destination directory,
 * and destination filename. Intended for diagnostic use during
 * development.
 */
void file_list_dump(void);

#endif
