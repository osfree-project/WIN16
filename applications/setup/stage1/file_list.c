/*!
 * @file file_list.c
 * @brief Implementation of the file-copy registry used during Stage 1
 *        Setup to track files scheduled for copying from installation
 *        disks to the target directories.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "log.h"
#include "file_list.h"

/*!
 * @brief Head pointer of the global file-copy linked list.
 *
 * NULL when the list is empty or has been freed. Managed exclusively
 * by file_list_add_entry() and file_list_free_all().
 */
static FileCopyEntry *file_list_head = NULL;

/*!
 * @brief Appends a new file-copy entry to the tail of the master list.
 *
 * Allocates a FileCopyEntry node with malloc() and copies each supplied
 * string into freshly malloc'd buffers. When memory allocation fails
 * for any field, the partially-built node is freed and the call returns
 * without modifying the list. The new node is linked at the tail of
 * the master list.
 *
 * @param[in] disk        Source disk character ('1'..'9'), or -1 for a full-path source.
 * @param[in] source_name Source filename, or NULL.
 * @param[in] dest_dir    Destination directory path, or NULL.
 * @param[in] dest_name   Destination filename, or NULL.
 */
void file_list_add_entry(char disk, const char *source_name, const char *dest_dir, const char *dest_name) {
    FileCopyEntry *new_entry;
    FileCopyEntry *current;

//    log_message("file_list_add_entry: Adding file copy entry - disk: %d, source: '%s', dest_dir: '%s', dest_name: '%s'",
//                disk, source_name, dest_dir, dest_name);

    /* Create new entry */
    new_entry = (FileCopyEntry *)malloc(sizeof(FileCopyEntry));
    if (!new_entry) {
        log_message("file_list_add_entry: ERROR - memory allocation failed for new entry");
        return;
    }

    /* Initialize fields */
    new_entry->disk = disk;

    new_entry->source_name = (char *)malloc(strlen(source_name) + 1);
    if (new_entry->source_name) {
        strcpy(new_entry->source_name, source_name);
    } else {
        log_message("file_list_add_entry: ERROR - memory allocation failed for source_name");
        free(new_entry);
        return;
    }

    new_entry->dest_dir = (char *)malloc(strlen(dest_dir) + 1);
    if (new_entry->dest_dir) {
        strcpy(new_entry->dest_dir, dest_dir);
    } else {
        log_message("file_list_add_entry: ERROR - memory allocation failed for dest_dir");
        free(new_entry->source_name);
        free(new_entry);
        return;
    }

    new_entry->dest_name = (char *)malloc(strlen(dest_name) + 1);
    if (new_entry->dest_name) {
        strcpy(new_entry->dest_name, dest_name);
    } else {
        log_message("file_list_add_entry: ERROR - memory allocation failed for dest_name");
        free(new_entry->source_name);
        free(new_entry->dest_dir);
        free(new_entry);
        return;
    }

    new_entry->next = NULL;

    /* Add to linked list */
    if (!file_list_head) {
        file_list_head = new_entry;
    } else {
        current = file_list_head;
        while (current->next) {
            current = current->next;
        }
        current->next = new_entry;
    }

//    log_message("file_list_add_entry: File copy entry added successfully");
}

/*!
 * @brief Builds a new list containing copies of every entry whose disk
 *        field matches @p disk.
 *
 * Walks the master list and deep-copies matching entries into a
 * separately-linked list. The caller owns the returned list and must
 * release it with file_list_free_entries(). When memory allocation
 * fails for any copy, the partially-built list is freed and NULL
 * is returned.
 *
 * @param[in] disk Disk character to filter by.
 * @return Head of the new list, or NULL when no entries match or
 *         memory allocation fails.
 * @retval NULL No entries with the given disk character were found,
 *              or memory allocation failed for any copy.
 */
FileCopyEntry *file_list_get_entries_by_disk(char disk) {
    FileCopyEntry *current;
    FileCopyEntry *disk_entries = NULL;
    FileCopyEntry *disk_entries_tail = NULL;
    FileCopyEntry *new_disk_entry;

//    log_message("file_list_get_entries_by_disk: Getting entries for disk %d", disk);

    current = file_list_head;
    while (current) {
        if (current->disk == disk) {
            /* Create a copy of the entry for the disk list */
            new_disk_entry = (FileCopyEntry *)malloc(sizeof(FileCopyEntry));
            if (!new_disk_entry) {
                log_message("file_list_get_entries_by_disk: ERROR - memory allocation failed for disk entry copy");
                file_list_free_entries(disk_entries);
                return NULL;
            }
            new_disk_entry->disk = current->disk;

            new_disk_entry->source_name = (char *)malloc(strlen(current->source_name) + 1);
            if (new_disk_entry->source_name) {
                strcpy(new_disk_entry->source_name, current->source_name);
            } else {
                log_message("file_list_get_entries_by_disk: ERROR - memory allocation failed for source_name copy");
                free(new_disk_entry);
                file_list_free_entries(disk_entries);
                return NULL;
            }

            new_disk_entry->dest_dir = (char *)malloc(strlen(current->dest_dir) + 1);
            if (new_disk_entry->dest_dir) {
                strcpy(new_disk_entry->dest_dir, current->dest_dir);
            } else {
                log_message("file_list_get_entries_by_disk: ERROR - memory allocation failed for dest_dir copy");
                free(new_disk_entry->source_name);
                free(new_disk_entry);
                file_list_free_entries(disk_entries);
                return NULL;
            }

            new_disk_entry->dest_name = (char *)malloc(strlen(current->dest_name) + 1);
            if (new_disk_entry->dest_name) {
                strcpy(new_disk_entry->dest_name, current->dest_name);
            } else {
                log_message("file_list_get_entries_by_disk: ERROR - memory allocation failed for dest_name copy");
                free(new_disk_entry->source_name);
                free(new_disk_entry->dest_dir);
                free(new_disk_entry);
                file_list_free_entries(disk_entries);
                return NULL;
            }

            new_disk_entry->next = NULL;

            /* Add to disk entries list */
            if (!disk_entries) {
                disk_entries = new_disk_entry;
                disk_entries_tail = new_disk_entry;
            } else {
                disk_entries_tail->next = new_disk_entry;
                disk_entries_tail = new_disk_entry;
            }
        }
        current = current->next;
    }

//    log_message("file_list_get_entries_by_disk: Found entries for disk %d", disk);

    return disk_entries;
}

/*!
 * @brief Zero-allocation iteration over the entries of one disk.
 *
 * Returns the first master-list entry whose disk field matches @p disk.
 * Combined with file_list_next_by_disk() this lets callers walk a
 * disk's entries without deep-copying them - the master list can hold
 * every file of all five disks and still leave the heap intact.
 *
 * @param[in] disk Disk character to filter by.
 * @return First matching entry, or NULL when none match.
 */
FileCopyEntry *file_list_first_by_disk(char disk) {
    FileCopyEntry *current = file_list_head;
    while (current && current->disk != disk) {
        current = current->next;
    }
    return current;
}

/*!
 * @brief Continues zero-allocation iteration started by
 *        file_list_first_by_disk().
 *
 * @param[in] disk Disk character being iterated.
 * @param[in] prev Last entry returned for this disk.
 * @return Next matching entry after @p prev, or NULL at the end.
 */
FileCopyEntry *file_list_next_by_disk(char disk, FileCopyEntry *prev) {
    FileCopyEntry *current;
    if (!prev) {
        return NULL;
    }
    current = prev->next;
    while (current && current->disk != disk) {
        current = current->next;
    }
    return current;
}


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
int file_list_get_unique_disks(char *disks, int max_disks) {
    FileCopyEntry *current;
    int disk_count = 0;
    int i;
    int found;

//    log_message("file_list_get_unique_disks: Getting unique disks list");

    if (!disks || max_disks <= 0) {
        return 0;
    }

    current = file_list_head;
    while (current && disk_count < max_disks) {
        found = 0;
        /* Check if disk already in list */
        for (i = 0; i < disk_count; i++) {
            if (disks[i] == current->disk) {
                found = 1;
                break;
            }
        }
        if (!found) {
            disks[disk_count] = current->disk;
            disk_count++;
        }
        current = current->next;
    }

//    log_message("file_list_get_unique_disks: Found %d unique disks", disk_count);

    return disk_count;
}

/*!
 * @brief Dumps the contents of the master file-copy list to the log.
 *
 * Iterates the list and emits one log_message() call per entry,
 * showing the disk character, source name, destination directory,
 * and destination filename. Intended for diagnostic use during
 * development.
 */
void file_list_dump(void) {
    FileCopyEntry *current;
    int count = 0;

//    log_message("file_list_dump: Dumping file list contents");

    current = file_list_head;
    while (current) {
        log_message("file_list_dump: Entry %d - disk: %d, source: '%s', dest_dir: '%s', dest_name: '%s'",
                    count, current->disk, current->source_name, current->dest_dir, current->dest_name);
        count++;
        current = current->next;
    }

//    log_message("file_list_dump: Total %d entries in file list", count);
}

/*!
 * @brief Releases every node in the master file-copy list.
 *
 * Walks the list, calling free() on each node's source_name, dest_dir,
 * dest_name, and the node itself. Resets the head pointer to NULL on
 * exit. Safe to call on an already-empty list.
 */
void file_list_free_all(void) {
    FileCopyEntry *current;
    FileCopyEntry *next;
    int count = 0;

//    log_message("file_list_free_all: Freeing all file copy entries");

    current = file_list_head;
    while (current) {
        next = current->next;
        if (current->source_name) free(current->source_name);
        if (current->dest_dir) free(current->dest_dir);
        if (current->dest_name) free(current->dest_name);
        free(current);
        count++;
        current = next;
    }

    file_list_head = NULL;

//    log_message("file_list_free_all: Freed %d file copy entries", count);
}

/*!
 * @brief Releases every node in a file-copy entries list.
 *
 * Walks the list returned by file_list_get_entries_by_disk(), calling
 * free() on each node's source_name, dest_dir, dest_name, and the node
 * itself. Does not modify the master list. Safe to call with a NULL
 * head pointer.
 *
 * @param[in,out] entries Head of the entries list to free; may be NULL.
 */
void file_list_free_entries(FileCopyEntry *entries) {
    FileCopyEntry *current;
    FileCopyEntry *next;
    int count = 0;

//    log_message("file_list_free_entries: Freeing file copy entries list");

    current = entries;
    while (current) {
        next = current->next;
        if (current->source_name) free(current->source_name);
        if (current->dest_dir) free(current->dest_dir);
        if (current->dest_name) free(current->dest_name);
        free(current);
        count++;
        current = next;
    }

//    log_message("file_list_free_entries: Freed %d file copy entries", count);
}
