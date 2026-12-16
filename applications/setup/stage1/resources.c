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
#include "section_list.h"
#include "disk_list.h"
#include "machine_list.h"
#include "mouse_list.h"
#include "kbdtype_list.h"
#include "kbdtable_list.h"
#include "language_list.h"
#include "network_list.h"

/*!
 * @brief Language code returned by get_current_language().
 *
 * Holds the currently selected setup language as a three-letter code.
 * Fixed to "usa" at initialization; the language selection UI is not
 * implemented yet, so the value never changes at run time.
 */
static char current_language[MAX_LANGUAGE_LENGTH] = "usa";

/*! @brief Split one raw INF line into key / value / condition per the
 *  section grammar: "key=value", "key,value,condition" or bare key;
 *  trims whitespace and strips surrounding quotes from values. Static
 *  duplicate of inf_parser.c's parse_section_line (the component keeps two
 *  copies of the same algorithm — known duplication).
 *  @param [in] line Raw line from a loaded INF section. Not modified.
 *  @param [out] key Parsed key pointer into the function's line copy (caller-owned buffer).
 *  @param [out] value Parsed value pointer (NULL when the line is key-only).
 *  @param [out] condition Parsed condition pointer (NULL when absent).
 */
static void parse_section_line(const char* line, char** key, char** value, char** condition) {
    char line_copy[256];
    char *equal_sign;
    char *comma_pos;
    char *temp;
    char *end_ptr;
    char *second_comma;
    
    *key = NULL;
    *value = NULL;
    *condition = NULL;
    
    if (!line || strlen(line) == 0) return;
    
    strncpy(line_copy, line, sizeof(line_copy) - 1);
    line_copy[sizeof(line_copy) - 1] = '\0';
    
    temp = line_copy;
    while (*temp && isspace((unsigned char)*temp)) temp++;
    if (*temp == '\0' || *temp == ';') return;
    
    end_ptr = line_copy + strlen(line_copy) - 1;
    while (end_ptr > line_copy && isspace((unsigned char)*end_ptr)) {
        *end_ptr = '\0';
        end_ptr--;
    }
    
    equal_sign = strchr(line_copy, '=');
    comma_pos = strchr(line_copy, ',');
    
    if (equal_sign) {
        *equal_sign = '\0';
        *key = line_copy;
        *value = equal_sign + 1;
        
        while (**key && isspace((unsigned char)**key)) (*key)++;
        end_ptr = *key + strlen(*key) - 1;
        while (end_ptr > *key && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        
        while (**value && isspace((unsigned char)**value)) (*value)++;
        end_ptr = *value + strlen(*value) - 1;
        while (end_ptr > *value && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        
        if ((*value)[0] == '"' && (*value)[strlen(*value)-1] == '"') {
            memmove(*value, *value + 1, strlen(*value) - 2);
            (*value)[strlen(*value) - 2] = '\0';
        }
    }
    else if (comma_pos) {
        *comma_pos = '\0';
        *key = line_copy;
        
        second_comma = strchr(comma_pos + 1, ',');
        if (second_comma) {
            *second_comma = '\0';
            *value = comma_pos + 1;
            *condition = second_comma + 1;
        } else {
            *value = comma_pos + 1;
            *condition = NULL;
        }
        
        while (**key && isspace((unsigned char)**key)) (*key)++;
        end_ptr = *key + strlen(*key) - 1;
        while (end_ptr > *key && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        
        while (**value && isspace((unsigned char)**value)) (*value)++;
        end_ptr = *value + strlen(*value) - 1;
        while (end_ptr > *value && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        
        if (*condition) {
            while (**condition && isspace((unsigned char)**condition)) (*condition)++;
            end_ptr = *condition + strlen(*condition) - 1;
            while (end_ptr > *condition && isspace((unsigned char)*end_ptr)) {
                *end_ptr = '\0';
                end_ptr--;
            }
        }
    }
    else {
        *key = line_copy;
        *value = line_copy;
        
        while (**key && isspace((unsigned char)**key)) (*key)++;
        end_ptr = *key + strlen(*key) - 1;
        while (end_ptr > *key && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
    }
}


/*! @brief Like get_string, but returns a malloc'd copy of `default_value`
 *  when the key is absent (caller frees either way).
 *  @param [in] section INF section name. Not modified.
 *  @param [in] key Key to match. Not modified.
 *  @param [in] default_value Fallback copied when no match. Not modified.
 *  @return malloc'd value copy when matched, malloc'd default copy on miss.
 *  @retval NULL Both the key and the default are absent/NULL (nothing to copy).
 */
char* get_string_default(const char* section, const char* key, const char* default_value) {
    char far * far *lines;
    int line_count;
    int i;
    char* result;
    
    /* Use inf_section_find directly instead of get_section_lines */
    if (inf_section_find((const char far *)section, &lines, &line_count)) {
        for (i = 0; i < line_count; i++) {
            char *line_key;
            char *line_value;
            char *line_condition;
            
            parse_section_line((const char*)lines[i], &line_key, &line_value, &line_condition);
            
            if (line_key && strcmp(line_key, key) == 0) {
                result = NULL;
                if (line_value) {
                    result = (char*)malloc(strlen(line_value) + 1);
                    if (result) {
                        strcpy(result, line_value);
                    }
                }
                _ffree(lines);
                return result;
            }
        }
        _ffree(lines);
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

/*! @brief Return a malloc'd copy of the current language code (static
 *  "usa" placeholder; the language selection is not wired to the UI yet).
 *  @return malloc'd copy of current_language; caller frees.
 */
char* get_current_language(void) {
    char* result;
    
    result = (char*)malloc(strlen(current_language) + 1);
    if (result) {
        strcpy(result, current_language);
    }
    return result;
}


/*! @brief Free every in-memory INF structure: section list (all lines and
 *  section nodes) and all machine/disk/mouse/kbdtype/kbdtable/language/
 *  network lists. Called on setup exit and before re-loading an INF.
 */
void free_resources(void) {
    inf_sections_free_all();
    machine_list_free();
    disk_list_free_all();
    mouse_list_free();
    kbdtype_list_free();
    kbdtable_list_free();
    language_list_free();
    network_list_free();
}


/*! @brief Private-profile compatibility wrapper: get_string_default on the
 *  already-loaded INF. The `filename` argument is accepted for API
 *  compatibility and ignored — no file is read here.
 *  @param [in] section INF section name. Not modified.
 *  @param [in] key Key to match. Not modified.
 *  @param [in] default_val Fallback copied on miss. Not modified.
 *  @param [in] filename Ignored (values come from the loaded INF only).
 *  @return malloc'd copy of value or default; NULL when both absent.
 */
//char* get_private_profile_string(const char* section, const char* key, 
//                                const char* default_val, const char* filename) {
//    return get_string_default(section, key, default_val);
//}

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
