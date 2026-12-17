/*!
 * @file string_utils.c
 * @brief Platform-independent string utilities for osFree.
 *
 * Provides StrTrimInternal() for whitespace and quote trimming,
 * and StrDup() for far-memory string duplication. These functions
 * abstract over Windows lstrcpy/lstrlen and DOS _fstrcpy/_fstrlen
 * via macros defined in string_utils.h.
 *
 * (c) osFree Project 2002-2026, https://www.osFree.org
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "string_utils.h"
#include "mem_platf.h"
#include <ctype.h>

/*!
 * @brief Trims leading/trailing whitespace and removes surrounding quotes.
 *
 * Advances the string pointer past leading spaces and tabs, then
 * null-terminates after the last non-whitespace character. When the
 * trimmed result is enclosed in double quotes (e.g. "value"), the
 * quotes are removed by shifting the string contents left.
 *
 * @param[in,out] str String to trim in place; modified directly.
 *                    NULL is a safe no-op.
 */
void StrTrimInternal(LPSTR str) {
    LPSTR start;
    LPSTR end;
    int len;

    if (!str) return;

    while (*str == ' ' || *str == '\t') str++;
    if (*str == '\0') return;

    end = str + STRLEN(str) - 1;
    while (end > str && (*end == ' ' || *end == '\t')) {
        *end = '\0';
        end--;
    }

    len = STRLEN(str);
    if (len >= 2 && str[0] == '"' && str[len-1] == '"') {
        MEMMOVE(str, str+1, len-2);
        str[len-2] = '\0';
    }
}

/*!
 * @brief Duplicates a string into freshly allocated far memory.
 *
 * Allocates a buffer via ALLOC() (far heap on DOS, GlobalAlloc on
 * Windows), copies the source string with STRCPY(), and returns the
 * new pointer. The caller owns the result and must release it with
 * FREE().
 *
 * @param[in] s Source string to duplicate; may be NULL.
 * @return Far pointer to the duplicated string, or NULL when @p s
 *         is NULL or allocation fails.
 * @retval NULL Input was NULL or memory allocation failed.
 * @retval non-NULL Newly allocated far string; caller must FREE().
 */
LPSTR StrDup(LPCSTR s) {
    LPSTR d;
    int len;
    if (!s) return NULL;
    len = STRLEN(s);
    d = (LPSTR)ALLOC(len + 1);
    if (d) {
        STRCPY(d, s);
    }
    return d;
}
