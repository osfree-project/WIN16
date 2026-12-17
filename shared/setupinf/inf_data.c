/*!
 * (c) osFree Project 2002-2026, https://www.osFree.org
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*!
 * @file inf_data.c
 * @brief Accumulating parser for the SETUP.INF [data] section.
 *
 * Written in the same style as inf_language.c and inf_keyboard.c so that
 * the file can be relocated into the setupinf library unchanged: on
 * migration, delete the shim block below and include setupinf_internal.h
 * instead. No function body needs editing.
 */

#include "setupinf_internal.h"

/*!
 * @brief Converts a far decimal string to long, stopping at the first
 *        non-digit.
 *
 * Mirrors AtoiFarLocal() from inf_country.c but returns long: the
 * neededspace values exceed the 16-bit int range.
 *
 * @param[in] s String to convert; may be NULL.
 * @return Converted value, or 0 when @p s is NULL or has no digits.
 * @retval 0 The string is NULL, empty, or has no leading decimal digits.
 */
static long AtolFarLocal(LPCSTR s)
{
    long result = 0;
    int  sign = 1;

    if (!s) return 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1; s++; }
    else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') {
        result = result * 10 + (*s - '0');
        s++;
    }
    return sign * result;
}

/*!
 * @brief Replaces a far string field with a copy of a bounded source range.
 *
 * Releases any previous value before allocating, so a repeated key does
 * not leak. A zero length produces an allocated empty string, which lets
 * callers distinguish "key present but empty" from "key absent".
 *
 * @param[in,out] dst Address of the far string field to replace.
 * @param[in]     src Start of the source characters.
 * @param[in]     len Number of characters to copy.
 * @return TRUE on success, FALSE when allocation failed.
 * @retval TRUE  The field holds a newly allocated copy of the source range.
 * @retval FALSE Far-memory allocation failed; the field is left NULL.
 */
static BOOL SetFarString(LPSTR FAR *dst, LPCSTR src, int len)
{
    LPSTR tmp;

    if (*dst) {
        FREE(*dst);
        *dst = NULL;
    }
    tmp = (LPSTR)ALLOC(len + 1);
    if (!tmp) return FALSE;
    if (len > 0) MEMMOVE(tmp, src, len);
    tmp[len] = '\0';
    *dst = tmp;
    return TRUE;
}

/*!
 * @brief Applies one [data] line to an accumulating DATA_ENTRY.
 *
 * Recognises the documented [data] keys and stores the value in the
 * matching field. Leading whitespace is skipped before the comment test,
 * so indented comment lines are rejected. Lines without '=' are rejected,
 * which also discards orphan comment-continuation lines. Values may be
 * bare or double-quoted; only @c logodata_2x_file has its disk prefix
 * separated, all other values are stored verbatim.
 *
 * @param[in]     line  Raw line from the [data] section. Not modified.
 * @param[in,out] entry Structure to update. Must be zeroed by the caller
 *                      before the first call; the parser does not reset it.
 * @return TRUE when a known key was applied, FALSE otherwise.
 * @retval TRUE  A recognised key was parsed and stored in @p entry.
 * @retval FALSE The line is empty, a comment, has no '=', carries an
 *               unknown key, or a far-memory allocation failed.
 * @note Unlike InfParseLanguageLine and InfParseKeyboardLine, this parser
 *       accumulates across calls and never clears @p entry. A repeated key
 *       overwrites the previous value and releases its far memory.
 */
BOOL InfParseDataLine(LPCSTR line, DATA_ENTRY FAR *entry)
{
    LPCSTR p, q, keyEnd, valStart, valEnd;
    LPSTR  keyBuf;
    int    keyLen, valLen;
    BOOL   ok;

    if (!line || !entry) return FALSE;

    p = line;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == ';' || *p == '\0') return FALSE;

    q = STRCHR(p, '=');
    if (!q) return FALSE;

    keyEnd = q;
    while (keyEnd > p && (*(keyEnd-1) == ' ' || *(keyEnd-1) == '\t'))
        keyEnd--;
    keyLen = (int)(keyEnd - p);
    if (keyLen <= 0) return FALSE;

    keyBuf = (LPSTR)ALLOC(keyLen + 1);
    if (!keyBuf) return FALSE;
    MEMMOVE(keyBuf, p, keyLen);
    keyBuf[keyLen] = '\0';

    valStart = q + 1;
    while (*valStart == ' ' || *valStart == '\t') valStart++;
    if (*valStart == '"') {
        valStart++;
        valEnd = STRCHR(valStart, '"');
        if (!valEnd) valEnd = valStart + STRLEN(valStart);
    } else {
        valEnd = valStart + STRLEN(valStart);
        while (valEnd > valStart &&
               (*(valEnd-1) == ' ' || *(valEnd-1) == '\t'))
            valEnd--;
    }
    valLen = (int)(valEnd - valStart);

    ok = TRUE;

    if (STRCMPI(keyBuf, "neededspace386") == 0) {
        entry->neededspace386 = AtolFarLocal(valStart);
    }
    else if (STRCMPI(keyBuf, "neededspace286") == 0) {
        entry->neededspace286 = AtolFarLocal(valStart);
    }
    else if (STRCMPI(keyBuf, "neededspaceNet") == 0) {
        entry->neededspace_net = AtolFarLocal(valStart);
    }
    else if (STRCMPI(keyBuf, "defxlat") == 0) {
        entry->defxlat = (int)AtolFarLocal(valStart);
    }
    else if (STRCMPI(keyBuf, "startup") == 0) {
        ok = SetFarString(&entry->startup, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "defdir") == 0) {
        ok = SetFarString(&entry->defdir, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "shortname") == 0) {
        ok = SetFarString(&entry->shortname, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "welcome") == 0) {
        ok = SetFarString(&entry->welcome, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "deflang") == 0) {
        ok = SetFarString(&entry->deflang, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "defkeydll") == 0) {
        ok = SetFarString(&entry->defkeydll, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "exec") == 0) {
        ok = SetFarString(&entry->exec, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "execcmd") == 0) {
        ok = SetFarString(&entry->execcmd, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "readme") == 0) {
        ok = SetFarString(&entry->readme, valStart, valLen);
    }
    else if (STRCMPI(keyBuf, "2xlogodata") == 0) {
        LPCSTR colon = valStart;
        while (colon < valEnd && *colon != ':') colon++;
        if (colon < valEnd && (colon - valStart) == 1 &&
            ((*valStart >= '1' && *valStart <= '9') ||
             (*valStart >= 'A' && *valStart <= 'Z'))) {
            entry->logodata_2x_disk = (*valStart >= '1' && *valStart <= '9')
                                    ? (*valStart - '0')
                                    : (10 + (*valStart - 'A'));
            valStart = colon + 1;
            while (valStart < valEnd &&
                   (*valStart == ' ' || *valStart == '\t'))
                valStart++;
            valLen = (int)(valEnd - valStart);
        } else {
            entry->logodata_2x_disk = 0;
        }
        ok = SetFarString(&entry->logodata_2x_file, valStart, valLen);
    }
    else {
        ok = FALSE;
    }

    FREE(keyBuf);
    return ok;
}

/*!
 * @brief Releases every far string in a DATA_ENTRY and zeroes the structure.
 *
 * @param[in,out] entry Structure to release; may be NULL or already zeroed.
 */
void InfFreeDataEntry(DATA_ENTRY FAR *entry)
{
    if (!entry) return;
    if (entry->startup)          { FREE(entry->startup);          entry->startup = NULL; }
    if (entry->defdir)           { FREE(entry->defdir);           entry->defdir = NULL; }
    if (entry->shortname)        { FREE(entry->shortname);        entry->shortname = NULL; }
    if (entry->welcome)          { FREE(entry->welcome);          entry->welcome = NULL; }
    if (entry->deflang)          { FREE(entry->deflang);          entry->deflang = NULL; }
    if (entry->defkeydll)        { FREE(entry->defkeydll);        entry->defkeydll = NULL; }
    if (entry->exec)             { FREE(entry->exec);             entry->exec = NULL; }
    if (entry->execcmd)          { FREE(entry->execcmd);          entry->execcmd = NULL; }
    if (entry->logodata_2x_file) { FREE(entry->logodata_2x_file); entry->logodata_2x_file = NULL; }
    if (entry->readme)           { FREE(entry->readme);           entry->readme = NULL; }
    MEMSET(entry, 0, sizeof(DATA_ENTRY));
}
