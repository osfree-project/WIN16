/*!
 * @file file_utils.c
 * @brief File-system utility functions for the Setup program.
 *
 * Provides file existence and size checks, free-disk-space queries,
 * recursive directory creation, file copying with upgrade-mode version
 * awareness, and LZ-compressed file detection/expansion.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <malloc.h>
#include <dos.h>
#include "file_utils.h"
#include "log.h"

/*!
 * @brief Checks whether the source file is newer than the destination.
 *
 * Compares modification times via stat(). Returns 1 when the source is
 * newer, when the destination does not exist, or when the source cannot
 * be stat'ed.
 *
 * @param[in] source Path of the source file.
 * @param[in] dest   Path of the destination file.
 * @return 1 if the source should be copied over the destination,
 *         0 if the destination is newer or of the same age.
 * @retval 1 Source is newer, destination does not exist, or the source cannot be stat'ed.
 * @retval 0 Destination is newer than or the same age as the source.
 */
int is_source_file_newer(const char *source, const char *dest) {
    struct stat source_stat, dest_stat;
    
    if (stat(source, &source_stat) != 0) {
        return 1; /* Source doesn't exist? Shouldn't happen, but copy anyway */
    }
    
    if (stat(dest, &dest_stat) != 0) {
        return 1; /* Destination doesn't exist, definitely copy */
    }
    
    /* Compare modification times */
    if (source_stat.st_mtime > dest_stat.st_mtime) {
        return 1; /* Source is newer */
    }
    
    return 0; /* Source is older or same */
}

/*!
 * @brief Checks whether a file exists and is openable for reading.
 *
 * Attempts to open the file in binary read mode and closes it immediately.
 *
 * @param[in] filename Path of the file to check.
 * @return 1 if the file exists, 0 otherwise.
 * @retval 1 File exists and is openable for reading.
 * @retval 0 File does not exist.
 */
int file_exists(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (file) {
        fclose(file);
        return 1;
    }
    return 0;
}

/*!
 * @brief Returns the size of a file in bytes.
 *
 * @param[in] filename Path of the file.
 * @return File size in bytes, or -1 if the file cannot be stat'ed.
 * @retval -1 The file cannot be stat'ed.
 */
long file_size(const char *filename) {
    struct stat st;
    if (stat(filename, &st) == 0) {
        return st.st_size;
    }
    return -1;
}

/*!
 * @brief Returns the free disk space on the drive containing the given path.
 *
 * Uses _dos_getdiskfree() with the drive letter extracted from the path.
 *
 * @param[in] path Path whose drive is queried. Must be at least two
 *                 characters (drive letter + colon).
 * @return Free space in bytes, or -1 on error.
 * @retval -1 The path is NULL, shorter than a drive specification, or the drive query failed.
 */
long get_free_disk_space(const char *path) {
    struct diskfree_t df;
    unsigned drive;
    
    if (path == NULL || strlen(path) < 2) return -1;
    
    drive = toupper(path[0]) - 'A' + 1;
    
    if (_dos_getdiskfree(drive, &df) == 0) {
        return (long)df.avail_clusters * (long)df.bytes_per_sector * (long)df.sectors_per_cluster;
    }
    return -1;
}

/*!
 * @brief Creates a directory, including all intermediate components.
 *
 * Walks the path character by character and calls mkdir() at each
 * backslash or slash boundary, creating parent directories as needed.
 *
 * @param[in] path Directory path to create. Ignored when NULL or empty.
 */
void create_directory(const char *path) {
    char tmp[MAX_PATH];
    char *p;
    
    if (path == NULL || strlen(path) == 0) return;
    
    strncpy(tmp, path, sizeof(tmp)-1);
    tmp[sizeof(tmp)-1] = '\0';
    
    /* Skip drive letter */
    p = tmp + 2;
    
    while (*p) {
        if (*p == '\\' || *p == '/') {
            char save_char = *p;
            *p = '\0';
            mkdir(tmp);
            *p = save_char;
        }
        p++;
    }
    mkdir(tmp);
}

/*!
 * @brief Copies a file from source to destination.
 *
 * Creates the destination directory tree if needed. Reads and writes
 * in 2048-byte chunks. Logs progress and errors via log_message().
 *
 * @param[in] source Path of the source file.
 * @param[in] dest   Path of the destination file.
 * @return 1 on success, 0 if either file cannot be opened or a write fails.
 * @retval 1 File copied successfully.
 * @retval 0 Arguments are NULL, a file cannot be opened, or a write failed.
 */
int copy_file(const char *source, const char *dest) {
    FILE *src, *dst;
    char buffer[2048];
    size_t bytes;
    char destDir[MAX_PATH];
    char *lastSlash;
    
    if (source == NULL || dest == NULL) return 0;
    
    log_message("Copying file: %s -> %s", source, dest);
    
    src = fopen(source, "rb");
    if (!src) {
        log_message("Error: Cannot open source file %s", source);
        return 0;
    }
    
    strncpy(destDir, dest, sizeof(destDir)-1);
    destDir[sizeof(destDir)-1] = '\0';
    lastSlash = strrchr(destDir, '\\');
    if (lastSlash) {
        *lastSlash = '\0';
        create_directory(destDir);
    }
    
    dst = fopen(dest, "wb");
    if (!dst) {
        log_message("Error: Cannot open destination file %s", dest);
        fclose(src);
        return 0;
    }
    
    while ((bytes = fread(buffer, 1, sizeof(buffer), src)) > 0) {
        if (fwrite(buffer, 1, bytes, dst) != bytes) {
            log_message("Error: Write failed for file %s", dest);
            fclose(src);
            fclose(dst);
            return 0;
        }
    }
    
    fclose(src);
    fclose(dst);
    log_message("Successfully copied: %s", source);
    return 1;
}

/*!
 * @brief Checks whether a file is LZ-compressed (SZDD format).
 *
 * Reads the first four bytes and compares them against the compression
 * signature 'S', 'Z', 'D', 0x88.
 *
 * @param[in] filename Path of the file to check.
 * @return 1 if the file carries the compression signature, 0 otherwise.
 * @retval 0 File is NULL, unreadable, shorter than 4 bytes, or lacks the SZDD signature.
 */
int is_compressed_file(const char *filename) {
    FILE *file;
    unsigned char sig[4];
    
    if (filename == NULL) return 0;
    
    file = fopen(filename, "rb");
    if (!file) return 0;
    
    if (fread(sig, 1, 4, file) != 4) {
        fclose(file);
        return 0;
    }
    fclose(file);
    
    return (sig[0] == 'S' && sig[1] == 'Z' && sig[2] == 'D' && sig[3] == 0x88);
}

/*!
 * @brief Expands a compressed file, or copies it when not compressed.
 *
 * If the source is not compressed, delegates to copy_file(). Otherwise
 * invokes the external "expand" command via system(). On command
 * failure, falls back to a plain copy.
 *
 * @param[in] source Path of the (possibly compressed) source file.
 * @param[in] dest   Path of the destination file.
 * @return 1 on success, 0 on failure.
 * @retval 1 The expand command completed successfully.
 * @retval 0 Source or destination is NULL.
 */
int expand_file(const char *source, const char *dest) {
    char cmd[512];
    int result;
    
    if (source == NULL || dest == NULL) return 0;
    
    log_message("Expanding compressed file: %s -> %s", source, dest);
    
    if (!is_compressed_file(source)) {
        return copy_file(source, dest);
    }
    
    sprintf(cmd, "expand %s %s", source, dest);
    result = system(cmd);
    
    if (result != 0) {
        log_message("Expand command failed, falling back to copy");
        return copy_file(source, dest);
    }
    
    log_message("Expand command successful");
    return 1;
}
