/*! @file
 *  @brief INF data access layer: section-line parsing, INF-backed string
 *  resources (get_string*), CPU-specific section fallback, integer lookup,
 *  current-language stub and free_resources cleanup. "Private profile"
 *  wrappers read the in-memory INF (the filename argument is not used).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <malloc.h>
#include "resources.h"
#include "log.h"
#include "inf_parser.h"
#include "disk_list.h"
#include "machine_list.h"
#include "mouse_list.h"
#include "kbdtype_list.h"
#include "kbdtable_list.h"
#include "language_list.h"
#include "network_list.h"
#include "inf_data.h"
#include "display_list.h"

/*!
 * @brief Fallback language code used when [data].deflang is absent.
 *
 * Holds a three-letter setup language code. Consulted only when the
 * parsed [data] section supplies no deflang value; the language
 * selection UI is not implemented yet.
 */
static char current_language[MAX_LANGUAGE_LENGTH] = "usa";

/*! @brief Like get_string, but returns a malloc'd copy of `default_value`
 *  when the key is absent (caller frees either way).
 *  @param [in] section INF section name. Not modified.
 *  @param [in] key Key to match. Not modified.
 *  @param [in] default_value Fallback copied when no match. Not modified.
 *  @return malloc'd value copy when matched, malloc'd default copy on miss.
 *  @retval NULL Both the key and the default are absent/NULL (nothing to copy).
 */
char* get_string_default(const char* section, const char* key, const char* default_value) {
    LPINF_SECTION hSection;
    int line_count;
    int i;
    char* result;
    char line_buf[256];
    LPCSTR far_line;
    char *eq;
    char *k;
    char *v;
    char *p;

    hSection = InfFindSection(g_hInf, (LPCSTR)section);
    if (hSection) {
        line_count = InfGetLineCount(hSection);
        for (i = 0; i < line_count; i++) {
            far_line = InfGetLine(hSection, i);
            if (!far_line) {
                continue;
            }
            _fstrncpy(line_buf, far_line, sizeof(line_buf) - 1);
            line_buf[sizeof(line_buf) - 1] = '\0';

            k = line_buf;
            while (*k && isspace((unsigned char)*k)) k++;
            if (*k == '\0' || *k == ';') {
                continue;
            }

            eq = strchr(line_buf, '=');
            if (!eq) {
                continue;
            }
            *eq = '\0';

            k = line_buf;
            while (*k && isspace((unsigned char)*k)) k++;
            if (*k) {
                p = k + strlen(k) - 1;
                while (p > k && isspace((unsigned char)*p)) {
                    *p = '\0';
                    p--;
                }
            }

            v = eq + 1;
            while (*v && isspace((unsigned char)*v)) v++;
            if (*v) {
                p = v + strlen(v) - 1;
                while (p > v && isspace((unsigned char)*p)) {
                    *p = '\0';
                    p--;
                }
            }

            if (*v == '"' && strlen(v) >= 2 && v[strlen(v) - 1] == '"') {
                memmove(v, v + 1, strlen(v) - 2);
                v[strlen(v) - 2] = '\0';
            }

            if (strcmp(k, key) == 0) {
                result = (char*)malloc(strlen(v) + 1);
                if (result) {
                    strcpy(result, v);
                }
                return result;
            }
        }
    }

    if (default_value) {
        result = (char*)malloc(strlen(default_value) + 1);
        if (result) {
            strcpy(result, default_value);
        }
        return result;
    }
    return NULL;
}

/*! @brief Resolve a CPU-specific INF key: tries base_section.win386, then
 *  base_section.386 (CPU_386), base_section.286 (CPU_286), then the plain
 *  base_section. Used for per-CPU file lists and disk-space keys.
 *  @param [in] base_section Base section name. Not modified.
 *  @param [in] key Key to match in each candidate section. Not modified.
 *  @param [in] cpu_type CPU_8086/CPU_286/CPU_386 selector. Not modified.
 *  @return malloc'd copy of the first match, or NULL (caller frees).
 */
char* get_string_for_cpu(const char* base_section, const char* key, int cpu_type) {
    char section_name[100];
    char* result;
    
    if (cpu_type == CPU_386) {
        sprintf(section_name, "%s.win386", base_section);
        result = get_string_default(section_name, key, NULL);
        if (result) return result;
        
        sprintf(section_name, "%s.386", base_section);
        result = get_string_default(section_name, key, NULL);
        if (result) return result;
    } else if (cpu_type == CPU_286) {
        sprintf(section_name, "%s.286", base_section);
        result = get_string_default(section_name, key, NULL);
        if (result) return result;
    }
    
    return get_string_default(base_section, key, NULL);
}

/*! @brief Integer lookup: get_string(section,key) + atoi, or default_value
 *  when no match (string result is freed internally).
 *  @param [in] section INF section name. Not modified.
 *  @param [in] key Key to match. Not modified.
 *  @param [in] default_value Returned when the key is absent.
 *  @return atoi(value) or default_value.
 */
int get_int(const char* section, const char* key, int default_value) {
    char* str_val;
    int result;
    
    str_val = get_string_default(section, key, NULL);
    if (str_val) {
        result = atoi(str_val);
        free(str_val);
        return result;
    }
    return default_value;
}

/*! @brief Return a malloc'd copy of the active setup language code.
 *
 * Prefers deflang from the parsed [data] section; falls back to the
 * built-in current_language when [data] supplies no value. The language
 * selection UI is not wired yet, so no other source overrides it.
 *
 * @return malloc'd copy of the language code; caller frees.
 */
char* get_current_language(void) {
    char* result;
    char near_lang[MAX_LANGUAGE_LENGTH];
    unsigned int len;
    const char* source;

    if (g_data.deflang && g_data.deflang[0] != '\0') {
        len = _fstrlen(g_data.deflang);
        if (len >= sizeof(near_lang)) len = sizeof(near_lang) - 1;
        _fstrncpy(near_lang, g_data.deflang, len);
        near_lang[len] = '\0';
        source = near_lang;
    } else {
        source = current_language;
    }

    result = (char*)malloc(strlen(source) + 1);
    if (result) {
        strcpy(result, source);
    }
    return result;
}


/*! @brief Free every in-memory INF structure: section list (all lines and
 *  section nodes) and all machine/disk/mouse/kbdtype/kbdtable/language/
 *  network lists. Called on setup exit and before re-loading an INF.
 */
void free_resources(void)
{
    if (g_hInf) {
        InfClose(g_hInf);
        g_hInf = NULL;
    }
    machine_list_free();
    display_list_free();
    disk_list_free_all();
    mouse_list_free();
    kbdtype_list_free();
    kbdtable_list_free();
    language_list_free();
    network_list_free();
    InfFreeDataEntry(&g_data);
}

/*! @brief Private-profile integer wrapper: get_int semantics over the
 *  loaded INF (filename argument ignored, same as get_private_profile_string).
 *  @param [in] section INF section name. Not modified.
 *  @param [in] key Key to match. Not modified.
 *  @param [in] default_val Returned when the key is absent.
 *  @param [in] filename Ignored.
 *  @return atoi(value) or default_val.
 */
int get_private_profile_int(const char* section, const char* key, 
                           int default_val, const char* filename) {
    char* str_val;
    int result;
    
    str_val = get_string_default(section, key, NULL);
    if (str_val) {
        result = atoi(str_val);
        free(str_val);
        return result;
    }
    return default_val;
}
