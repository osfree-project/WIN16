/*!

   (c) osFree Project 2002-2026, <https://www.osFree.org>
 
   SPDX-License-Identifier: BSD-3-Clause

*/
/*!
 * @file setupinf.c
 * @brief INF file parsing and section retrieval for osFree Setup.
 *
 * Implements the core INF API: opening/closing INF files, finding
 * sections by name, retrieving line counts and individual lines.
 * Supports both Windows (HFILE-based) and DOS (FILE*-based) backends
 * via macros defined in setupinf_internal.h.
 */

 /* setupinf.c */
#include "setupinf_internal.h"

#if defined(__WINDOWS__) || defined(_WINDOWS)
/*!
 * @brief Reads one line from an INF file into a far buffer on DOS.
 *
 * Standard fgets() accepts a near char* in the DOS16 C runtime, but the
 * caller's buffer is allocated via _fmalloc() and is therefore far.
 * This wrapper reads into an automatic near buffer on the stack and
 * copies the result into the far destination with _fstrcpy(), preserving
 * the correct segment. CR/LF line endings are consumed by fgets() and
 * do not appear in the output buffer.
 *
 * @param[in]  f       Open file handle returned by fopen() in "rt" mode.
 *                     Must not be NULL; undefined behaviour otherwise.
 * @param[out] far_buf Far-allocated destination buffer to receive the
 *                     line contents; must have room for at least @p size
 *                     bytes. The string is NUL-terminated on success.
 * @param[in]  size    Capacity of @p far_buf in bytes, including the
 *                     NUL terminator. Read length is capped at
 *                     min(size, 511) to fit the internal near buffer.
 *
 * @return Non-zero when a line was successfully read, zero on EOF or
 *         read error.
 * @retval 1 A line (possibly empty) was stored into @p far_buf.
 * @retval 0 End-of-file was reached before any character could be
 *           read, or an I/O error occurred on the underlying stream.
 *
 * @note This function is compiled only for the DOS target (when neither
 *       _WINDOWS nor WINDOWS is defined); the Windows build uses a
 *       separate InfReadLine() implementation based on _lread().
 */
int InfReadLine(INF_FILE_HANDLE f, LPSTR buf, int size) {
    static char szReadBuf[512];
    static int  nBufPos = 0, nBufSize = 0;
    int i = 0;
    char c;

    while (i < size - 1) {
        if (nBufPos >= nBufSize) {
            nBufSize = _lread(f, szReadBuf, sizeof(szReadBuf));
            if (nBufSize <= 0) break;
            nBufPos = 0;
        }
        c = szReadBuf[nBufPos++];
        if (c == '\r') {
            if (nBufPos < nBufSize && szReadBuf[nBufPos] == '\n')
                nBufPos++;
            break;
        } else if (c == '\n') {
            break;
        } else {
            buf[i++] = c;
        }
    }
    buf[i] = '\0';
    return (i > 0 || nBufSize > 0) ? 1 : 0;
}
#else
/*!
 * @brief Reads one line from an INF file into a far buffer on DOS.
 *
 * Standard fgets() accepts a near char* in the DOS16 C runtime, but the
 * caller's buffer is allocated via _fmalloc() and is therefore far.
 * This wrapper reads into an automatic near buffer on the stack and
 * copies the result into the far destination with _fstrcpy(), preserving
 * the correct segment. CR/LF line endings are consumed by fgets() and
 * do not appear in the output buffer.
 *
 * @param[in]  f       Open file handle returned by fopen() in "rt" mode.
 *                     Must not be NULL; undefined behaviour otherwise.
 * @param[out] far_buf Far-allocated destination buffer to receive the
 *                     line contents; must have room for at least @p size
 *                     bytes. The string is NUL-terminated on success.
 * @param[in]  size    Capacity of @p far_buf in bytes, including the
 *                     NUL terminator. Read length is capped at
 *                     min(size, 511) to fit the internal near buffer.
 *
 * @return Non-zero when a line was successfully read, zero on EOF or
 *         read error.
 * @retval 1 A line (possibly empty) was stored into @p far_buf.
 * @retval 0 End-of-file was reached before any character could be
 *           read, or an I/O error occurred on the underlying stream.
 *
 * @note This function is compiled only for the DOS target (when neither
 *       _WINDOWS nor WINDOWS is defined); the Windows build uses a
 *       separate InfReadLine() implementation based on _lread().
 */
int InfReadLine(INF_FILE_HANDLE f, LPSTR far_buf, int size) {
    char near_buf[512];
    int max_read = (size < 512) ? size : 511;
    int len;
    if (!fgets(near_buf, max_read, f)) {
        return 0;
    }
    len = strlen(near_buf);
    while (len > 0 && (near_buf[len - 1] == '\n' || near_buf[len - 1] == '\r')) {
        len--;
        near_buf[len] = '\0';
    }
    _fstrcpy(far_buf, near_buf);
    return 1;
}
/*!
 * @brief Opens an INF file, handling far-to-near pointer conversion on DOS.
 *
 * On DOS builds, @p filename is a far pointer (LPSTR), but fopen() accepts
 * only near pointers. This helper copies the filename into a stack-allocated
 * near buffer before calling fopen(). On Windows builds, this is a direct
 * wrapper around _lopen().
 *
 * @param[in] filename Far-allocated path to the INF file.
 * @return File handle on success, or HFILE_ERROR on failure.
 */
INF_FILE_HANDLE InfOpenFile(LPCSTR filename) {
    char near_filename[260];
    unsigned int len = _fstrlen(filename);
    if (len >= sizeof(near_filename)) len = sizeof(near_filename) - 1;
    _fstrncpy(near_filename, filename, len);
    near_filename[len] = '\0';
    return fopen(near_filename, "rt");
}
#endif

/*!
 * @brief Opens an INF file and allocates a handle for section retrieval.
 *
 * Allocates an INF_FILE structure and copies the filename into far memory.
 * The file is not read at this point; sections are loaded on-demand by
 * InfFindSection() when first requested.
 *
 * @param[in] filename Path to the INF file to open.
 * @return Handle to the opened INF file, or NULL on allocation failure.
 * @retval NULL Memory allocation failed for the INF_FILE structure or
 *              the filename copy.
 * @retval non-NULL Successfully allocated INF handle; ready for
 *                  InfFindSection() calls.
 */
HINF InfOpen(LPCSTR filename) {
    HINF hInf;
    LPSTR nameCopy;

    if (!filename) {
        return NULL;
    }

    hInf = (HINF)ALLOC(sizeof(INF_FILE));
    if (!hInf) {
        return NULL;
    }

    nameCopy = (LPSTR)ALLOC(STRLEN(filename) + 1);
    if (!nameCopy) {
        FREE(hInf);
        return NULL;
    }

    STRCPY(nameCopy, filename);

    hInf->filename = nameCopy;
    hInf->firstSection = NULL;
    return hInf;
}

/*!
 * @brief Closes an INF file and releases all associated memory.
 *
 * Calls InfClearAllCache() to free all cached sections and lines,
 * then frees the filename string and the INF_FILE structure itself.
 * Safe to call with a NULL handle (no-op).
 *
 * @param[in] hInf Handle returned by InfOpen(), or NULL.
 */
void InfClose(HINF hInf) {
    if (!hInf) return;
    InfClearAllCache(hInf);
    if (hInf->filename) FREE(hInf->filename);
    FREE(hInf);
}

/*!
 * @brief Frees all cached sections and lines from an INF file handle.
 *
 * Walks the linked list of sections, freeing each section's name,
 * all line strings, the lines array, and the section node itself.
 * Resets the firstSection pointer to NULL. Does not close the file
 * or free the filename; use InfClose() for full cleanup.
 *
 * @param[in,out] hInf Handle whose cache is to be cleared; may be NULL.
 */
void InfClearAllCache(HINF hInf) {
    LPINF_SECTION sec, next;
    int i;

    if (!hInf) return;

    sec = hInf->firstSection;
    while (sec) {
        next = sec->next;
        if (sec->name) FREE(sec->name);
        if (sec->lines) {
            for (i = 0; i < sec->lineCount; i++) {
                if (sec->lines[i]) FREE(sec->lines[i]);
            }
            FREE(sec->lines);
        }
        FREE(sec);
        sec = next;
    }
    hInf->firstSection = NULL;
}

/*!
 * @brief Removes a specific section from the INF file cache.
 *
 * Searches the linked list for a section whose name matches
 * @p sectionName (case-insensitive), unlinks it, and frees all
 * associated memory (name, lines array, line strings, and the
 * section node). Other sections remain cached.
 *
 * @param[in,out] hInf Handle to search and modify; may be NULL.
 * @param[in]     sectionName Section name without brackets (e.g. "data").
 */
void InfFreeSection(HINF hInf, LPCSTR sectionName) {
    LPINF_SECTION prev = NULL, sec;
    int i;

    if (!hInf || !sectionName) return;

    sec = hInf->firstSection;
    while (sec) {
        if (STRCMPI(sec->name, sectionName) == 0) {
            if (prev)
                prev->next = sec->next;
            else
                hInf->firstSection = sec->next;

            if (sec->name) FREE(sec->name);
            if (sec->lines) {
                for (i = 0; i < sec->lineCount; i++)
                    if (sec->lines[i]) FREE(sec->lines[i]);
                FREE(sec->lines);
            }
            FREE(sec);
            return;
        }
        prev = sec;
        sec = sec->next;
    }
}

/*!
 * @brief Finds a section by name, loading it from disk if not cached.
 *
 * First checks the in-memory cache for a section with the requested
 * name (case-insensitive). When absent, opens the INF file, scans
 * for a line matching "[sectionName]", reads all subsequent non-comment
 * lines into a new section structure, caches it, and closes the file.
 *
 * @param[in] hInf Handle returned by InfOpen().
 * @param[in] sectionName Section name without brackets (e.g. "data").
 * @return Pointer to the section structure, or NULL when not found
 *         or when the file cannot be opened.
 * @retval NULL Section not present in the INF file, file open failed,
 *              or memory allocation failed.
 * @retval non-NULL Pointer to the cached INF_SECTION structure;
 *                  owned by @p hInf, do not free directly.
 */
LPINF_SECTION InfFindSection(HINF hInf, LPCSTR sectionName) {
    LPINF_SECTION sec;
    INF_FILE_HANDLE file;
    LPSTR         lineBuf;
    int           inTarget = 0;
    LPINF_SECTION newSec = NULL;

    if (!hInf || !sectionName) {
        return NULL;
    }

    sec = hInf->firstSection;
    while (sec) {
        if (STRCMPI(sec->name, sectionName) == 0) {
            return sec;
        }
        sec = sec->next;
    }

    file = INF_FILE_OPEN(hInf->filename);
    if (file == HFILE_ERROR) {
        return NULL;
    }

    lineBuf = (LPSTR)ALLOC(256);
    if (!lineBuf) {
        INF_FILE_CLOSE(file);
        return NULL;
    }

    while (INF_READ_LINE(file, lineBuf, 256)) {
        if (lineBuf[0] == '[') {
            LPSTR pEnd = STRCHR(lineBuf, ']');
            if (pEnd) {
                *pEnd = '\0';
                if (STRCMPI(lineBuf + 1, sectionName) == 0) {
                    inTarget = 1;
                } else if (inTarget) {
                    break;              /* next section header: stop */
                } else {
                    inTarget = 0;
                }
            }
        } else if (inTarget && lineBuf[0] != ';' && lineBuf[0] != '\0') {
            LPSTR lineCopy;

            if (!newSec) {
                newSec = (LPINF_SECTION)ALLOC(sizeof(INF_SECTION));
                if (!newSec) break;
                newSec->name = (LPSTR)ALLOC(STRLEN(sectionName) + 1);
                STRCPY(newSec->name, sectionName);
                newSec->lines = NULL;
                newSec->lineCount = 0;
                newSec->linesAllocated = 0;
                newSec->next = NULL;
            }
            if (newSec->lineCount >= newSec->linesAllocated) {
                int newAlloc;
                LPINF_LINE newLines;

                newAlloc = newSec->linesAllocated ? newSec->linesAllocated + 16 : 16;
		newLines = (newSec->linesAllocated ? ((LPINF_LINE)REALLOC(newSec->lines, newAlloc * sizeof(INF_LINE))) : ((LPINF_LINE)ALLOC(newAlloc * sizeof(INF_LINE))));
                if (!newLines) break;
                newSec->lines = newLines;
                newSec->linesAllocated = newAlloc;
            }
            lineCopy = (LPSTR)ALLOC(STRLEN(lineBuf) + 1);
            if (!lineCopy) break;
            STRCPY(lineCopy, lineBuf);
            newSec->lines[newSec->lineCount++] = lineCopy;
        } else if (inTarget && lineBuf[0] == '[') {
            break;
        }
    }

    FREE(lineBuf);
    INF_FILE_CLOSE(file);

    if (newSec) {
        newSec->next = hInf->firstSection;
        hInf->firstSection = newSec;
     
        return newSec;
    }
    return NULL;
}

/*!
 * @brief Returns the number of lines in a section.
 *
 * @param[in] hSection Section handle returned by InfFindSection().
 * @return Number of lines in the section, or 0 when @p hSection is NULL.
 */
int InfGetLineCount(LPINF_SECTION hSection) {
    return hSection ? hSection->lineCount : 0;
}

/*!
 * @brief Retrieves a specific line from a section by index.
 *
 * @param[in] hSection Section handle returned by InfFindSection().
 * @param[in] index Zero-based line index within the section.
 * @return Far pointer to the line string, or NULL when out of bounds
 *         or when @p hSection is NULL. The pointer is owned by the
 *         section and must not be freed by the caller.
 * @retval NULL Invalid index or NULL section handle.
 * @retval non-NULL Far pointer to the line string; valid until
 *                  InfClose() or InfFreeSection() is called.
 */
LPCSTR InfGetLine(LPINF_SECTION hSection, int index) {
    if (!hSection || index < 0 || index >= hSection->lineCount)
        return NULL;
    return hSection->lines[index];
}

/*!
* @brief Trims leading/trailing spaces and tabs from a line in place.
* @param[in,out] str Line to trim; modified in place.
*/
static void InfTrimMachineLine(LPSTR str) {
    LPSTR start = str;
    LPSTR end;
    if (!str || *str == '\0') return;
    while (*start == ' ' || *start == '\t') start++;
    end = start + STRLEN(start) - 1;
    while (end > start && (*end == ' ' || *end == '\t')) {
        *end = '\0';
        end--;
    }
    if (start != str) STRCPY(str, start);
}


/*!
* @brief Tests whether a trimmed line begins a new [machine] entry.
* A valid header has the form "description", "machine_id" with optional
* whitespace around the comma. Any other shape is rejected.
* @param[in] line Candidate line, already trimmed of leading blanks.
* @return Non-zero when the line matches the header pattern.
*/
static int InfIsMachineStartLine(LPSTR line) {
    LPSTR q2, q3, q4;
    if (!line || *line != '"') return 0;
    q2 = STRCHR(line + 1, '"');
    if (!q2) return 0;
    q3 = STRCHR(q2 + 1, ',');
    if (!q3) return 0;
    q3++;
    while (*q3 == ' ' || *q3 == '\t') q3++;
    if (*q3 != '"') return 0;
    q4 = STRCHR(q3 + 1, '"');
    return q4 != NULL;
}

BOOL InfParseMachineEntry(LPINF_SECTION hSection, int start_index,
                          int *next_index, MACHINE_ENTRY FAR *entry) {
    int line_count;
    int i;
    int field_index = 0;
    int found = 0;
    LPSTR lineBuf;
    if (!hSection || !entry || !next_index) return FALSE;
    line_count = InfGetLineCount(hSection);
    *next_index = line_count;
    lineBuf = (LPSTR)ALLOC(256);
    if (!lineBuf) return FALSE;
    for (i = start_index; i < line_count; i++) {
        LPCSTR far_line = InfGetLine(hSection, i);
        LPSTR p;
        unsigned int len;
        if (!far_line) continue;
        len = STRLEN(far_line);
        if (len > 255) len = 255;
        _fstrncpy(lineBuf, far_line, len);
        lineBuf[len] = '\0';
        p = lineBuf;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0' || *p == ';') continue;
        if (InfIsMachineStartLine(p)) {
            if (found) {
                *next_index = i;
                break;
            }
            {
                LPSTR q2 = STRCHR(p + 1, '"');
                LPSTR q3 = q2 ? STRCHR(q2 + 1, ',') : NULL;
                LPSTR q4 = NULL;
                if (q3) {
                    q3++;
                    while (*q3 == ' ' || *q3 == '\t') q3++;
                    if (*q3 == '"') q4 = STRCHR(q3 + 1, '"');
                }
                if (q2 && q4) {
                    int dlen = (int)(q2 - p) - 1;
                    int ilen = (int)(q4 - q3) - 1;
                    if (dlen > 0) {
                        entry->description = (LPSTR)ALLOC(dlen + 1);
                        if (entry->description) {
                            _fstrncpy(entry->description, p + 1, dlen);
                            entry->description[dlen] = '\0';
                        }
                    }
                    if (ilen > 0) {
                        entry->machine_id = (LPSTR)ALLOC(ilen + 1);
                        if (entry->machine_id) {
                            _fstrncpy(entry->machine_id, q3 + 1, ilen);
                            entry->machine_id[ilen] = '\0';
                        }
                    }
                    found = 1;
                    field_index = 0;
                }
            }
            continue;
        }
        if (!found) continue;
        {
            LPSTR comment = STRCHR(p, ';');
            LPSTR value;
            LPSTR copy;
            if (comment) *comment = '\0';
            InfTrimMachineLine(p);
            if (*p == '\0') continue;
            value = p;
            {
                unsigned int vlen = STRLEN(value);
                if (vlen >= 2 && value[0] == '"' && value[vlen - 1] == '"') {
                    value[vlen - 1] = '\0';
                    value++;
                }
            }
            copy = (LPSTR)ALLOC(STRLEN(value) + 1);
            if (copy) STRCPY(copy, value);
            switch (field_index) {
            case 0:
                if (copy && STRCMPI(copy, "system") == 0) {
                    FREE(copy);
                    copy = (LPSTR)ALLOC(STRLEN("system.drv") + 1);
                    if (copy) STRCPY(copy, "system.drv");
                }
                entry->system_drv = copy;
                break;
            case 1: entry->kbd_drv = copy; break;
            case 2: entry->kbd_type = copy; break;
            case 3: entry->mouse_drv = copy; break;
            case 4: entry->disp_drv = copy; break;
            case 5: entry->sound_drv = copy; break;
            case 6: entry->comm_drv = copy; break;
            case 7: entry->himem_switch = copy; break;
            case 8: entry->ebios = copy; break;
            default:
                if (entry->cookie_count < 10) {
                    entry->cookies[entry->cookie_count] = copy;
                    entry->cookie_count++;
                } else if (copy) {
                    FREE(copy);
                }
                break;
            }
            field_index++;
        }
    }
    FREE(lineBuf);
    return (BOOL)found;
}

void InfFreeMachineEntry(MACHINE_ENTRY FAR *entry) {
    int i;
    if (!entry) return;
    if (entry->description) FREE(entry->description);
    if (entry->machine_id) FREE(entry->machine_id);
    if (entry->system_drv) FREE(entry->system_drv);
    if (entry->kbd_drv) FREE(entry->kbd_drv);
    if (entry->kbd_type) FREE(entry->kbd_type);
    if (entry->mouse_drv) FREE(entry->mouse_drv);
    if (entry->disp_drv) FREE(entry->disp_drv);
    if (entry->sound_drv) FREE(entry->sound_drv);
    if (entry->comm_drv) FREE(entry->comm_drv);
    if (entry->himem_switch) FREE(entry->himem_switch);
    if (entry->ebios) FREE(entry->ebios);
    for (i = 0; i < 10; i++) {
        if (entry->cookies[i]) FREE(entry->cookies[i]);
        entry->cookies[i] = NULL;
    }
    entry->description = NULL;
    entry->machine_id = NULL;
    entry->system_drv = NULL;
    entry->kbd_drv = NULL;
    entry->kbd_type = NULL;
    entry->mouse_drv = NULL;
    entry->disp_drv = NULL;
    entry->sound_drv = NULL;
    entry->comm_drv = NULL;
    entry->himem_switch = NULL;
    entry->ebios = NULL;
    entry->cookie_count = 0;
}
