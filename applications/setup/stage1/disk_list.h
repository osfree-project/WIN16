/*!
 * @file disk_list.h
 * @brief In-memory registry of installation disk descriptors parsed from
 *        the [disks] section of SETUP.INF.
 *
 * Each disk entry maps a single-character disk identifier ('1'..'9') to
 * its source path, volume label, and tag string. The list is populated by
 * parse_disks_section() and queried during the file-copy phase to resolve
 * source paths for files referenced by disk prefix.
 */
#ifndef DISK_LIST_H
#define DISK_LIST_H

/*!
 * @brief Singly-linked list node describing one installation disk.
 *
 * Holds the disk identifier character and three far-allocated strings
 * (path, label, tag). All three strings are allocated with _fmalloc()
 * and must be released with _ffree() by disk_list_free_all().
 */
typedef struct DiskInfo {
    /*! @brief Disk identifier character ('1'..'9') used as prefix in file-copy sections. */
    int disk;
    /*! @brief Far-allocated source path for this disk (e.g., "A:\\"). */
    char far *path;
    /*! @brief Far-allocated volume label string. */
    char far *label;
    /*! @brief Far-allocated disk tag string. */
    char far *tag;
    /*! @brief Pointer to the next node in the list, or NULL at the tail. */
    struct DiskInfo *next;
} DiskInfo;

/* Disk list operations */

/*!
 * @brief Inserts a new disk entry at the head of the list.
 *
 * Allocates a new DiskInfo node and duplicates the supplied near strings
 * into far memory via _fmalloc()/_fstrcpy(). If memory allocation fails
 * for the node, the call is silently ignored.
 *
 * @param[in] disk  Disk identifier character ('1'..'9').
 * @param[in] path  Source path string, or NULL.
 * @param[in] label Volume label string, or NULL.
 * @param[in] tag   Disk tag string, or NULL.
 */
void disk_list_add(int disk, const char* path, const char* label, const char* tag);

/*!
 * @brief Searches the list for a disk entry matching the given identifier.
 *
 * @param[in] disk Disk identifier character to search for.
 * @return Pointer to the matching DiskInfo node, or NULL when not found.
 */
DiskInfo* disk_list_find(int disk);

/*!
 * @brief Releases every node in the list and all associated far strings.
 *
 * Iterates the list, calling _ffree() on each non-NULL path/label/tag
 * and free() on the node itself. Resets the head pointer to NULL.
 */
void disk_list_free_all(void);

/* Disk information getters */

/*!
 * @brief Returns a near-heap copy of the path for the specified disk.
 *
 * The caller owns the returned memory and must free() it.
 *
 * @param[in] disk Disk identifier character.
 * @return malloc'd near copy of the path, or NULL when absent.
 */
char* get_disk_path(int disk);

/*!
 * @brief Returns a near-heap copy of the label for the specified disk.
 *
 * The caller owns the returned memory and must free() it.
 *
 * @param[in] disk Disk identifier character.
 * @return malloc'd near copy of the label, or NULL when absent.
 */
char* get_disk_label(int disk);

/*!
 * @brief Returns a near-heap copy of the tag for the specified disk.
 *
 * The caller owns the returned memory and must free() it.
 *
 * @param[in] disk Disk identifier character.
 * @return malloc'd near copy of the tag, or NULL when absent.
 */
char* get_disk_tag(int disk);

#endif
