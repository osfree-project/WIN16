#ifndef FILE_UTILS_H
#define FILE_UTILS_H

#include <stdio.h>
#include <sys/stat.h>

// @todo FIX THIS!!
#define MAX_PATH 260

int is_source_file_newer(const char *source, const char *dest);
int file_exists(const char *filename);
long file_size(const char *filename);
long get_free_disk_space(const char *path);
void create_directory(const char *path);
int copy_file(const char *source, const char *dest);
int is_compressed_file(const char *filename);
int expand_file(const char *source, const char *dest);
/*!
 * @brief Appends one source file to an open destination stream,
 *        expanding SZDD-compressed sources on the fly.
 *
 * Used by the WIN.COM builder: on the distribution disks the logo parts
 * are SZDD-compressed, while WIN.COM must contain the expanded bytes.
 * Applies the same '$'-variant name fallback as expand_file().
 *
 * @param[in]     src_path File to append (plain or SZDD-compressed).
 * @param[in,out] dst      Open destination stream.
 * @param[in,out] total    Running byte counter, increased on success.
 * @return 1 on success, 0 on any read/decompress/write failure.
 */
int append_expanded_part(const char *src_path, FILE *dst, unsigned long *total);


#endif
