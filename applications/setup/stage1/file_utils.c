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
    
//    log_message("Copying file: %s -> %s", source, dest);
    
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
//        log_message("Error: Cannot open destination file %s", dest);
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
//    log_message("Successfully copied: %s", source);
    return 1;
}

/*!
@brief Decompresses an SZDD LZSS stream into an open destination file.
The source stream must already be positioned past the 14-byte header.
Uses a 4096-byte sliding window pre-filled with spaces and starting at
offset 4080, as defined by the Microsoft COMPRESS format. The window is
allocated with _fmalloc() in far memory because the near heap of the
16-bit DGROUP segment cannot hold it. Each control byte carries eight
flags processed least-significant bit first: a set bit introduces one
literal byte, a clear bit introduces a two-byte match descriptor whose
low twelve bits give the window offset and whose low nibble gives the
match length minus three. Output is accumulated in a 2048-byte buffer
to keep the number of write calls low on slow media.
@param[in]  src      Source stream positioned after the SZDD header.
@param[out] dst      Destination stream opened for binary writing.
@param[in]  out_size Expected uncompressed length from the header.
@return 1 when exactly @p out_size bytes were written, 0 on failure.
@retval 1 Decompression completed and the produced length matches.
@retval 0 Out of memory, truncated input, write error, or length mismatch.
*/
static int szdd_decompress(FILE *src, FILE *dst, unsigned long out_size) {
    unsigned char far *window;
    unsigned char out_buf[2048];
    unsigned int out_used;
    unsigned int window_pos;
    unsigned long produced;
    unsigned int control;
    unsigned int mask;
    unsigned int match_off;
    unsigned int match_len;
    unsigned int i;
    int c;
    int b1;
    int b2;
    int ok;

    window = (unsigned char far *)_fmalloc(4096);
    if (!window) {
//        log_message("szdd_decompress: ERROR - cannot allocate window");
        return 0;
    }
    _fmemset(window, 0x20, 4096);

    out_used = 0;
    window_pos = 4096 - 16;
    produced = 0;
    control = 0;
    mask = 0;
    ok = 1;

    while (produced < out_size) {
        if (mask == 0) {
            c = fgetc(src);
            if (c == EOF) {
                ok = 0;
                break;
            }
            control = (unsigned int)c;
            mask = 1;
        }

        if (control & mask) {
            c = fgetc(src);
            if (c == EOF) {
                ok = 0;
                break;
            }
            window[window_pos] = (unsigned char)c;
            window_pos = (window_pos + 1) & 0x0FFF;
            out_buf[out_used++] = (unsigned char)c;
            produced++;
        } else {
            b1 = fgetc(src);
            b2 = fgetc(src);
            if (b1 == EOF || b2 == EOF) {
                ok = 0;
                break;
            }
            match_off = (unsigned int)b1 | (((unsigned int)b2 & 0xF0) << 4);
            match_len = ((unsigned int)b2 & 0x0F) + 3;
            for (i = 0; i < match_len && produced < out_size; i++) {
                c = window[(match_off + i) & 0x0FFF];
                window[window_pos] = (unsigned char)c;
                window_pos = (window_pos + 1) & 0x0FFF;
                out_buf[out_used++] = (unsigned char)c;
                produced++;
                if (out_used == sizeof(out_buf)) {
                    if (fwrite(out_buf, 1, out_used, dst) != out_used) {
                        ok = 0;
                        break;
                    }
                    out_used = 0;
                }
            }
            if (!ok) {
                break;
            }
        }

        if (out_used == sizeof(out_buf)) {
            if (fwrite(out_buf, 1, out_used, dst) != out_used) {
                ok = 0;
                break;
            }
            out_used = 0;
        }

        mask <<= 1;
        if (mask == 0x100) {
            mask = 0;
        }
    }

    if (ok && out_used > 0) {
        if (fwrite(out_buf, 1, out_used, dst) != out_used) {
            ok = 0;
        }
    }

    _ffree(window);

    if (ok && produced != out_size) {
//        log_message("szdd_decompress: ERROR - length mismatch, expected %lu, got %lu",
//                    out_size, produced);
        ok = 0;
    }

    return ok;
}


/*!
@brief Checks whether a file is LZ-compressed (SZDD format).
Reads the first eight bytes and compares them against the full SZDD
signature 'S', 'Z', 'D', 'D', 0x88, 0xF0, 0x27, 0x33 as written by the
Microsoft COMPRESS utility on the distribution disks.
@param[in] filename Path of the file to check.
@return 1 if the file carries the compression signature, 0 otherwise.
@retval 0 File is NULL, unreadable, shorter than 8 bytes, or lacks the SZDD signature.
*/
int is_compressed_file(const char *filename) {
    FILE *file;
    unsigned char sig[8];
    if (filename == NULL) return 0;
    file = fopen(filename, "rb");
    if (!file) return 0;
    if (fread(sig, 1, 8, file) != 8) {
        fclose(file);
        return 0;
    }
    fclose(file);
    return (sig[0] == 'S' && sig[1] == 'Z' && sig[2] == 'D' && sig[3] == 'D'
            && sig[4] == 0x88 && sig[5] == 0xF0
            && sig[6] == 0x27 && sig[7] == 0x33);
}

/*!
@brief Expands a compressed file, or copies it when not compressed.
Uncompressed sources are delegated to copy_file(). For SZDD sources the
14-byte header is read, the compression mode is verified to be 'A'
(LZSS), the uncompressed length is taken from the trailing little-endian
double word, the destination directory tree is created, and the stream
is decompressed in-process by szdd_decompress(). No external program is
started. A failed expansion removes the partial destination file so a
later upgrade-mode check cannot mistake it for an installed file.
@param[in] source Path of the (possibly compressed) source file.
@param[in] dest   Path of the destination file.
@return 1 on success, 0 on failure.
@retval 1 The file was expanded or copied successfully.
@retval 0 An argument is NULL, a file cannot be opened, the header is
        invalid, the compression mode is unsupported, or decompression
        or writing failed.
*/
int expand_file(const char *source, const char *dest) {
    FILE *src;
    FILE *dst;
    unsigned char header[14];
    unsigned long out_size;
    char destDir[MAX_PATH];
    char dollarSource[MAX_PATH];
    char *lastSlash;
    char *dotPos;
    int result;

    if (source == NULL || dest == NULL) return 0;

    /* Distribution disks rename some extensions with a trailing '$'
     * (SMARTDRV.SYS ships as SMARTDRV.SY$) while SETUP.INF lists the
     * real name. When the exact source is absent and not compressed,
     * retry with the '$' variant before giving up - like the original
     * Setup does. */
    if (!is_compressed_file(source) && !file_exists(source)) {
        strncpy(dollarSource, source, sizeof(dollarSource) - 1);
        dollarSource[sizeof(dollarSource) - 1] = '\0';
        dotPos = strrchr(dollarSource, '.');
        if (dotPos != NULL && dotPos[1] != '\0') {
            /* Replace the LAST character of the extension with '$' */
            dotPos[strlen(dotPos) - 1] = '$';
            if (is_compressed_file(dollarSource) || file_exists(dollarSource)) {
//                log_message("Source '%s' not found, using disk variant '%s'",
//                            source, dollarSource);
                source = dollarSource;
            }
        }
    }

    if (!is_compressed_file(source)) {
        return copy_file(source, dest);
    }

//    log_message("Expanding compressed file: %s -> %s", source, dest);

    src = fopen(source, "rb");
    if (!src) {
//        log_message("Error: Cannot open source file %s", source);
        return 0;
    }

    if (fread(header, 1, 14, src) != 14) {
//        log_message("Error: Cannot read SZDD header from %s", source);
        fclose(src);
        return 0;
    }

    if (header[8] != 'A') {
//        log_message("Error: Unsupported SZDD compression mode 0x%02X in %s",
//                    (unsigned int)header[8], source);
        fclose(src);
        return 0;
    }

    out_size = (unsigned long)header[10]
             | ((unsigned long)header[11] << 8)
             | ((unsigned long)header[12] << 16)
             | ((unsigned long)header[13] << 24);

    strncpy(destDir, dest, sizeof(destDir) - 1);
    destDir[sizeof(destDir) - 1] = '\0';
    lastSlash = strrchr(destDir, '\\');
    if (lastSlash) {
        *lastSlash = '\0';
        create_directory(destDir);
    }

    dst = fopen(dest, "wb");
    if (!dst) {
//        log_message("Error: Cannot open destination file %s", dest);
        fclose(src);
        return 0;
    }

    result = szdd_decompress(src, dst, out_size);

    fclose(src);
    fclose(dst);

    if (!result) {
//        log_message("Error: Expansion failed for %s", source);
        remove(dest);
        return 0;
    }

//    log_message("Successfully expanded: %s (%lu bytes)", source, out_size);
    return 1;
}

/*!
 * @brief Appends one source file to an open destination stream, expanding
 * SZDD-compressed sources on the fly.
 * Used by the WIN.COM builder, which concatenates WIN.CNF with the logo
 * code and logo data: on the distribution disks the logo files are
 * SZDD-compressed, and WIN.COM must contain the expanded bytes. When the
 * exact source name is absent, the '$'-renamed disk variant is tried,
 * mirroring expand_file(). The number of bytes written is added to
 * *total.
 * @param[in]     src_path File to append (plain or SZDD-compressed).
 * @param[in,out] dst      Open destination stream (WIN.COM being built).
 * @param[in,out] total    Running byte counter, increased on success.
 * @return 1 on success, 0 when the source cannot be read, the header is
 *         invalid, decompression fails, or writing fails.
 */
int append_expanded_part(const char *src_path, FILE *dst, unsigned long *total) {
    FILE *src;
    unsigned char header[14];
    unsigned char buffer[2048];
    unsigned long out_size;
    char dollarSource[MAX_PATH];
    char *dotPos;
    size_t bytes;
    int result;

    if (src_path == NULL || dst == NULL || total == NULL) return 0;

    src = fopen(src_path, "rb");
    if (!src) {
        /* '$'-variant fallback: distribution disks rename some
         * extensions with a trailing '$' (SMARTDRV.SYS -> SMARTDRV.SY$) */
        strncpy(dollarSource, src_path, sizeof(dollarSource) - 1);
        dollarSource[sizeof(dollarSource) - 1] = '\0';
        dotPos = strrchr(dollarSource, '.');
        if (dotPos != NULL && dotPos[1] != '\0') {
            dotPos[strlen(dotPos) - 1] = '$';
            src = fopen(dollarSource, "rb");
            if (src) {
//                log_message("Source '%s' not found, using disk variant '%s'",
//                            src_path, dollarSource);
                src_path = dollarSource;
            }
        }
        if (!src) {
//            log_message("append_expanded_part: Cannot open '%s'", src_path);
            return 0;
        }
    }

    /* Read the 14-byte candidate header once and classify in place:
     * at this point the heap is nearly exhausted (the whole five-disk
     * copy list is built), so extra fopen() calls inside
     * is_compressed_file() can fail and misclassify SZDD parts. */
    if (fread(header, 1, 14, src) != 14) {
//        log_message("append_expanded_part: Cannot read header from %s", src_path);
        fclose(src);
        return 0;
    }

    if (header[0] == 'S' && header[1] == 'Z' && header[2] == 'D' && header[3] == 'D'
        && header[4] == 0x88 && header[5] == 0xF0 && header[6] == 0x27
        && header[7] == 0x33 && header[8] == 'A') {
        /* SZDD source: decompress the remainder into dst */
        out_size = (unsigned long)header[10]
                 | ((unsigned long)header[11] << 8)
                 | ((unsigned long)header[12] << 16)
                 | ((unsigned long)header[13] << 24);
        result = szdd_decompress(src, dst, out_size);
        fclose(src);
        if (!result) {
//            log_message("append_expanded_part: Expansion failed for %s", src_path);
            return 0;
        }
        *total += out_size;
        return 1;
    }

    /* Plain file: write back the 14 buffered bytes, then append the rest */
    if (fwrite(header, 1, 14, dst) != 14) {
        fclose(src);
        return 0;
    }
    *total += 14;
    while ((bytes = fread(buffer, 1, sizeof(buffer), src)) > 0) {
        if (fwrite(buffer, 1, bytes, dst) != bytes) {
            fclose(src);
            return 0;
        }
        *total += bytes;
    }
    fclose(src);
    return 1;
}

