/*!
 * @file inf_parser.c
 * @brief INF-file parsing layer for Janus Stage 1 Setup.
 *
 * Reads hardware, display, keyboard, language, network and file-copy
 * sections from the SETUP.INF file via the setupinf library and
 * populates the corresponding in-memory lists. Also builds the master
 * file-copy list consumed by the copy phase and exposes the parsed
 * [data] section through the global @c g_data structure.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <malloc.h>
#include "resources.h"
#include "log.h"
#include "inf_parser.h"
#include "file_list.h"
#include "disk_list.h"
#include "machine_list.h"
#include "display_list.h"
#include "mouse_list.h"
#include "kbdtype_list.h"
#include "kbdtable_list.h"
#include "language_list.h"
#include "network_list.h"
#include "inf_data.h"

/*!
 * @brief Global parsed contents of the [data] section, zero-initialised.
 */
DATA_ENTRY g_data = {0};

/*!
 * @brief Strips the disk-letter prefix (e.g. "1:") from a filename in place.
 *
 * Scans for the first ':' character and shifts the remainder of the string
 * left so that the prefix including the colon is removed. When no colon is
 * present the string is left unchanged.
 *
 * @param[in,out] filename Filename buffer to modify in place.
 */
void remove_disk_prefix(char *filename) {
    char *colon_pos = strchr(filename, ':');
    if (colon_pos != NULL) {
        memmove(filename, colon_pos + 1, strlen(colon_pos + 1) + 1);
    }
}

/*!
 * @brief Trims leading/trailing whitespace and strips surrounding double quotes.
 *
 * The string is modified in place. Empty strings and NULL pointers are
 * silently ignored. When the trimmed result begins and ends with a double
 * quote, the pair is removed and the inner content is shifted left.
 *
 * @param[in,out] str Mutable string to trim.
 */
static void trim_string(char *str) {
    char *start = str;
    char *end;
    
    if (!str || strlen(str) == 0) return;
    
    /* Trim leading spaces */
    while (*start && isspace((unsigned char)*start)) start++;
    
    /* Trim trailing spaces */
    end = start + strlen(start) - 1;
    while (end > start && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
    
    /* Remove surrounding quotes if present */
    if (start[0] == '"' && end[0] == '"' && end > start) {
        memmove(start, start + 1, (end - start) - 1);
        start[(end - start) - 1] = '\0';
    }
    
    /* Move back to original if we trimmed leading spaces */
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
}

/*!
 * @brief Tests whether a line begins a new [machine] section entry.
 *
 * A valid machine-start line has the form "description", "machine_id"
 * with optional whitespace around the comma. Any other shape (missing
 * quotes, missing comma, malformed quoting) is rejected.
 *
 * @param[in] line Candidate line from the [machine] section.
 * @return 1 when the line matches the machine-start pattern, 0 otherwise.
 * @retval 1 The line begins with a quoted description followed by a comma
 *           and a quoted machine ID.
 * @retval 0 The line is NULL, does not start with a quote, lacks a comma
 *           between the two quoted fields, or has malformed quoting.
 */
static int is_machine_start_line(const char *line) {
    const char *temp = line;
    const char *first_quote, *second_quote, *comma_pos, *third_quote, *fourth_quote;
    
    if (!line || line[0] != '"') return 0;
    
    /* Skip leading whitespace */
    while (*temp && isspace((unsigned char)*temp)) temp++;
    if (*temp != '"') return 0;
    
    first_quote = temp;
    second_quote = strchr(first_quote + 1, '"');
    if (!second_quote) return 0;
    
    /* Look for comma after second quote */
    comma_pos = second_quote + 1;
    while (*comma_pos && isspace((unsigned char)*comma_pos)) comma_pos++;
    if (*comma_pos != ',') return 0;
    
    /* Look for third quote (start of ID) */
    third_quote = comma_pos + 1;
    while (*third_quote && isspace((unsigned char)*third_quote)) third_quote++;
    if (*third_quote != '"') return 0;
    
    fourth_quote = strchr(third_quote + 1, '"');
    if (!fourth_quote) return 0;
    
    return 1;
}

/*!
 * @brief Parses one machine entry beginning at @p start_index.
 *
 * Reads the description/ID line and then consumes subsequent continuation
 * lines, assigning them in order to system_drv, kbd_drv, kbd_type,
 * mouse_drv, disp_drv, sound_drv, comm_drv, himem_switch, ebios, and up
 * to ten cookies. Stops when the next machine entry begins or the section
 * ends. All string values are allocated in far memory; the caller must
 * release them via machine_list_clear().
 *
 * @param[in]  hSection    Handle to the [machine] INF section.
 * @param[in]  start_index Index of the first line of this entry.
 * @param[in]  line_count  Total number of lines in the section.
 * @param[out] entry       MachineEntry structure to populate.
 * @return Index of the first line belonging to the next entry, or
 *         @p line_count when the section ends.
 */
static int parse_machine_entry(LPINF_SECTION hSection, int start_index, int line_count, MachineEntry* entry) {
    int i;
    char line_copy[512];
    char *first_quote, *second_quote, *third_quote, *fourth_quote;
    char *temp;
    int desc_len;
    int found_machine = 0;
    int id_len;
    char *comma_pos;
    char *comment_pos;
    char *end_ptr;
    char near_desc[256];
    char near_id[100];
    int field_index;
    unsigned int line_len;
    LPCSTR far_line;

    /* Initialize entry */
    memset(entry, 0, sizeof(MachineEntry));
    field_index = 0;

    for (i = start_index; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;

        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';

        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;

        /* Check if this line starts a new machine entry */
        if (is_machine_start_line(temp)) {
            if (found_machine) {
                /* We found a new machine, return current index */
                return i;
            }

            /* Parse machine description and ID */
            first_quote = temp;
            second_quote = strchr(first_quote + 1, '"');
            if (second_quote != NULL) {
                /* Look for comma after second quote */
                comma_pos = second_quote + 1;
                while (*comma_pos && isspace((unsigned char)*comma_pos)) comma_pos++;
                if (*comma_pos == ',') {
                    /* Now look for third quote (start of ID) */
                    third_quote = comma_pos + 1;
                    while (*third_quote && isspace((unsigned char)*third_quote)) third_quote++;
                    if (*third_quote == '"') {
                        fourth_quote = strchr(third_quote + 1, '"');
                        if (fourth_quote != NULL) {
                            /* We have a valid machine description line */
                            desc_len = second_quote - (first_quote + 1);
                            if (desc_len > 0 && desc_len < (int)sizeof(near_desc)) {
                                strncpy(near_desc, first_quote + 1, desc_len);
                                near_desc[desc_len] = '\0';
                                trim_string(near_desc);

                                /* Allocate far memory for description */
                                entry->description = (char far*)_fmalloc(strlen(near_desc) + 1);
                                if (entry->description) {
                                    _fstrcpy(entry->description, near_desc);
                                }
                            }

                            /* Extract machine ID */
                            id_len = fourth_quote - (third_quote + 1);
                            if (id_len > 0 && id_len < (int)sizeof(near_id)) {
                                strncpy(near_id, third_quote + 1, id_len);
                                near_id[id_len] = '\0';
                                trim_string(near_id);

                                /* Allocate far memory for machine ID */
                                entry->machine_id = (char far*)_fmalloc(strlen(near_id) + 1);
                                if (entry->machine_id) {
                                    _fstrcpy(entry->machine_id, near_id);
                                }
                            }

                            log_message("parse_machine_entry: Found machine '%s' with ID '%s'", 
                                       near_desc, near_id);
                            found_machine = 1;
                            field_index = 0; /* Start with first field */
                            continue; /* Move to next line for field data */
                        }
                    }
                }
            }
        } else if (found_machine) {
            /* This is a continuation line for current machine configuration */
            temp = line_copy;

            /* Skip empty lines and comments in continuation */
            while (*temp && isspace((unsigned char)*temp)) temp++;
            if (*temp == '\0' || *temp == ';') continue;

            /* Remove comments from continuation lines */
            comment_pos = strchr(temp, ';');
            if (comment_pos) *comment_pos = '\0';

            /* Re-trim after comment removal */
            temp = line_copy;
            while (*temp && isspace((unsigned char)*temp)) temp++;
            if (*temp == '\0') continue;

            /* Trim the line */
            end_ptr = temp + strlen(temp) - 1;
            while (end_ptr > temp && isspace((unsigned char)*end_ptr)) {
                *end_ptr = '\0';
                end_ptr--;
            }

            /* Skip if empty after trimming */
            if (strlen(temp) == 0) continue;

            /* Trim quotes if present */
            trim_string(temp);

            if (strlen(temp) > 0) {
                char far *far_value;
                unsigned int temp_len = strlen(temp);

                /* Allocate far memory for the value */
                far_value = (char far*)_fmalloc(temp_len + 1);
                if (!far_value) {
                    log_message("parse_machine_entry: Memory allocation failed for field %d", field_index);
                    continue;
                }
                _fstrcpy(far_value, temp);

                /* Direct assignment to MachineEntry fields based on field index */
                switch (field_index) {
                    case 0: /* system_drv */
                        if (strcmp(temp, "system") == 0) {
                            if (entry->system_drv) _ffree(entry->system_drv);
                            entry->system_drv = (char far*)_fmalloc(strlen("system.drv") + 1);
                            if (entry->system_drv) _fstrcpy(entry->system_drv, "system.drv");
                            _ffree(far_value);
                        } else {
                            entry->system_drv = far_value;
                        }
                        log_message("parse_machine_entry: system_drv = '%s'", temp);
                        break;
                    case 1: /* kbd_drv */
                        entry->kbd_drv = far_value;
                        log_message("parse_machine_entry: kbd_drv = '%s'", temp);
                        break;
                    case 2: /* kbd_type */
                        entry->kbd_type = far_value;
                        log_message("parse_machine_entry: kbd_type = '%s'", temp);
                        break;
                    case 3: /* mouse_drv */
                        entry->mouse_drv = far_value;
                        log_message("parse_machine_entry: mouse_drv = '%s'", temp);
                        break;
                    case 4: /* disp_drv */
                        entry->disp_drv = far_value;
                        log_message("parse_machine_entry: disp_drv = '%s'", temp);
                        break;
                    case 5: /* sound_drv */
                        entry->sound_drv = far_value;
                        log_message("parse_machine_entry: sound_drv = '%s'", temp);
                        break;
                    case 6: /* comm_drv */
                        entry->comm_drv = far_value;
                        log_message("parse_machine_entry: comm_drv = '%s'", temp);
                        break;
                    case 7: /* himem_switch */
                        entry->himem_switch = far_value;
                        log_message("parse_machine_entry: himem_switch = '%s'", temp);
                        break;
                    case 8: /* ebios */
                        entry->ebios = far_value;
                        log_message("parse_machine_entry: ebios = '%s'", temp);
                        break;
                    default: /* cookies */
                        if (entry->cookie_count < 10) {
                            entry->cookies[entry->cookie_count] = far_value;
                            log_message("parse_machine_entry: cookie[%d] = '%s'", entry->cookie_count, temp);
                            entry->cookie_count++;
                        } else {
                            _ffree(far_value); /* Free if we exceed cookie limit */
                        }
                        break;
                }
                field_index++;
            }
        }
    }

    return line_count; /* Reached end of section */
}

/*!
 * @brief Parses the [disks] section and populates the global disk list.
 *
 * Each line must follow the form "N = path, label, tag" where N is a
 * single decimal digit '1'..'9'. Lines without a valid disk character,
 * without an '=', or without the two expected commas are skipped with a
 * log message. Results are appended to the disk list via disk_list_add().
 */
static void parse_disks_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[256];
    char disk_char;
    char path[256];
    char label[256];
    char tag[256];
    char *equal_pos;
    char *comma1, *comma2;
    unsigned int line_len;
    char *temp;
    char *disk_end;
    log_message("parse_disks_section: Starting disks section parsing");
    hSection = InfFindSection(g_hInf, "disks");
    if (!hSection) {
        log_message("parse_disks_section: No [disks] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_disks_section: Found [disks] section with %d lines", line_count);
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        /* Safely copy the line for processing */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';
        log_message("parse_disks_section: Processing line: '%s'", line_copy);
        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;
        /* Find the equal sign separating disk number from the rest */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_disks_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }
        /* Extract disk character (before '=') - get first non-space character */
        *equal_pos = '\0';
        /* Find the last non-space character before '=' */
        disk_end = equal_pos - 1;
        while (disk_end > temp && isspace((unsigned char)*disk_end)) {
            disk_end--;
        }
        if (disk_end >= temp) {
            disk_char = *disk_end;
        } else {
            log_message("parse_disks_section: WARNING - cannot extract disk character from: %s", line_copy);
            continue;
        }
        /* Validate disk character */
        if (disk_char < '1' || disk_char > '9') {
            log_message("parse_disks_section: WARNING - invalid disk character: '%c'", disk_char);
            continue;
        }
        /* Skip whitespace after '=' */
        equal_pos++;
        while (*equal_pos && isspace((unsigned char)*equal_pos)) equal_pos++;
        /* Now parse the three comma-separated values: path, label, tag */
        comma1 = strchr(equal_pos, ',');
        if (!comma1) {
            log_message("parse_disks_section: WARNING - no comma found in line: %s", line_copy);
            continue;
        }
        *comma1 = '\0';
        strncpy(path, equal_pos, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
        trim_string(path);
        comma1++;
        while (*comma1 && isspace((unsigned char)*comma1)) comma1++;
        comma2 = strchr(comma1, ',');
        if (!comma2) {
            log_message("parse_disks_section: WARNING - only one comma found in line: %s", line_copy);
            continue;
        }
        *comma2 = '\0';
        strncpy(label, comma1, sizeof(label) - 1);
        label[sizeof(label) - 1] = '\0';
        trim_string(label);
        comma2++;
        while (*comma2 && isspace((unsigned char)*comma2)) comma2++;
        strncpy(tag, comma2, sizeof(tag) - 1);
        tag[sizeof(tag) - 1] = '\0';
        trim_string(tag);
        log_message("parse_disks_section: Parsed disk '%c': path='%s', label='%s', tag='%s'",
                    disk_char, path, label, tag);
        /* Add to disk list */
        disk_list_add(disk_char, path, label, tag);
    }
    log_message("parse_disks_section: Disks section parsing completed");
}

/*!
 * @brief Parses the [machine] section and populates the global machine list.
 *
 * Walks the section through parse_machine_entry(), adding each fully
 * parsed MachineEntry to machine_list. After parsing, emits one log
 * message per entry listing every populated field for diagnostics.
 */
void parse_machine_section(void) {
    LPINF_SECTION hSection;
    int line_count;
    int i;
    int j;
    MachineEntry temp_entry;
    int current_index = 0;
    int machine_count = 0;
    int next_index;
    char desc_buffer[256];
    char value_buffer[256];

    log_message("parse_machine_section: Starting machine section parsing");

    /* Initialize machine list */
    machine_list_init();

    /* Use InfFindSection to get machine section */
    hSection = InfFindSection(g_hInf, "machine");
    if (!hSection) {
        log_message("parse_machine_section: No [machine] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_machine_section: Found [machine] section with %d lines", line_count);

    /* Parse machine entries */
    current_index = 0;
    while (current_index < line_count) {
        /* Initialize temp_entry for each machine */
        memset(&temp_entry, 0, sizeof(MachineEntry));

        next_index = parse_machine_entry(hSection, current_index, line_count, &temp_entry);

        if (temp_entry.description != NULL) {
            /* Add to machine list */
            machine_list_add(&temp_entry);
            machine_count++;

            /* Convert far string to near for logging */
            if (temp_entry.description) {
                unsigned int desc_len = _fstrlen(temp_entry.description);
                if (desc_len >= sizeof(desc_buffer)) {
                    desc_len = sizeof(desc_buffer) - 1;
                }
                _fstrncpy(desc_buffer, temp_entry.description, desc_len);
                desc_buffer[desc_len] = '\0';
            } else {
                strcpy(desc_buffer, "NULL");
            }
            log_message("parse_machine_section: Successfully added machine %d: '%s'",
                       machine_count, desc_buffer);
        } else {
            log_message("parse_machine_section: No machine found at index %d", current_index);
            /* If no machine found and no progress, break to avoid infinite loop */
            if (next_index <= current_index) {
                break;
            }
        }

        if (next_index <= current_index) {
            /* No progress made, break to avoid infinite loop */
            log_message("parse_machine_section: No progress, breaking loop at index %d", current_index);
            break;
        }
        current_index = next_index;
    }

    /* Log parsing results */
    log_message("parse_machine_section: Machine section parsing completed, found %d entries",
               machine_list_count());

    /* Log full details of each machine entry */
    for (i = 0; i < machine_list_count(); i++) {
        MachineEntry* entry = machine_list_get(i);
        if (entry) {
            /* Convert far strings to near for safe logging */
            if (entry->description) {
                unsigned int desc_len = _fstrlen(entry->description);
                if (desc_len >= sizeof(desc_buffer)) {
                    desc_len = sizeof(desc_buffer) - 1;
                }
                _fstrncpy(desc_buffer, entry->description, desc_len);
                desc_buffer[desc_len] = '\0';
            } else {
                strcpy(desc_buffer, "NULL");
            }
            log_message("  Machine %d: '%s'", i, desc_buffer);

            /* Log all fields */
            if (entry->machine_id) {
                unsigned int len = _fstrlen(entry->machine_id);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->machine_id, len);
                value_buffer[len] = '\0';
                log_message("    machine_id: '%s'", value_buffer);
            } else {
                log_message("    machine_id: NULL");
            }
            if (entry->system_drv) {
                unsigned int len = _fstrlen(entry->system_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->system_drv, len);
                value_buffer[len] = '\0';
                log_message("    system_drv: '%s'", value_buffer);
            } else {
                log_message("    system_drv: NULL");
            }
            if (entry->kbd_drv) {
                unsigned int len = _fstrlen(entry->kbd_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->kbd_drv, len);
                value_buffer[len] = '\0';
                log_message("    kbd_drv: '%s'", value_buffer);
            } else {
                log_message("    kbd_drv: NULL");
            }
            if (entry->kbd_type) {
                unsigned int len = _fstrlen(entry->kbd_type);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->kbd_type, len);
                value_buffer[len] = '\0';
                log_message("    kbd_type: '%s'", value_buffer);
            } else {
                log_message("    kbd_type: NULL");
            }
            if (entry->mouse_drv) {
                unsigned int len = _fstrlen(entry->mouse_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->mouse_drv, len);
                value_buffer[len] = '\0';
                log_message("    mouse_drv: '%s'", value_buffer);
            } else {
                log_message("    mouse_drv: NULL");
            }
            if (entry->disp_drv) {
                unsigned int len = _fstrlen(entry->disp_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->disp_drv, len);
                value_buffer[len] = '\0';
                log_message("    disp_drv: '%s'", value_buffer);
            } else {
                log_message("    disp_drv: NULL");
            }
            if (entry->sound_drv) {
                unsigned int len = _fstrlen(entry->sound_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->sound_drv, len);
                value_buffer[len] = '\0';
                log_message("    sound_drv: '%s'", value_buffer);
            } else {
                log_message("    sound_drv: NULL");
            }
            if (entry->comm_drv) {
                unsigned int len = _fstrlen(entry->comm_drv);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->comm_drv, len);
                value_buffer[len] = '\0';
                log_message("    comm_drv: '%s'", value_buffer);
            } else {
                log_message("    comm_drv: NULL");
            }
            if (entry->himem_switch) {
                unsigned int len = _fstrlen(entry->himem_switch);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->himem_switch, len);
                value_buffer[len] = '\0';
                log_message("    himem_switch: '%s'", value_buffer);
            } else {
                log_message("    himem_switch: NULL");
            }
            if (entry->ebios) {
                unsigned int len = _fstrlen(entry->ebios);
                if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                _fstrncpy(value_buffer, entry->ebios, len);
                value_buffer[len] = '\0';
                log_message("    ebios: '%s'", value_buffer);
            } else {
                log_message("    ebios: NULL");
            }
            /* Cookies */
            log_message("    cookies: %d entries", entry->cookie_count);
            for (j = 0; j < entry->cookie_count; j++) {
                if (entry->cookies[j]) {
                    unsigned int len = _fstrlen(entry->cookies[j]);
                    if (len >= sizeof(value_buffer)) len = sizeof(value_buffer) - 1;
                    _fstrncpy(value_buffer, entry->cookies[j], len);
                    value_buffer[len] = '\0';
                    log_message("      [%d]: '%s'", j, value_buffer);
                } else {
                    log_message("      [%d]: NULL", j);
                }
            }
        } else {
            log_message("  Machine %d: NULL entry", i);
        }
    }
}

/*!
 * @brief Splits a comma-separated INF value line into quoted-aware fields.
 *
 * Commas inside double-quoted ranges are treated as part of the field,
 * not as separators. The input line is modified in place: separator
 * commas are replaced with NUL terminators, and each entry of @p fields
 * points into @p line. Whitespace immediately after each comma is skipped.
 *
 * @param[in,out] line       Mutable line to split.
 * @param[out]    fields     Array receiving up to @p max_fields pointers.
 * @param[in]     max_fields Capacity of @p fields.
 * @return Number of fields actually extracted.
 */
static int parse_display_fields(char *line, char *fields[], int max_fields) {
    int field_count = 0;
    char *ptr = line;
    int in_quotes = 0;
    char *field_start = ptr;
    
    while (*ptr && field_count < max_fields) {
        if (*ptr == '"') {
            in_quotes = !in_quotes;
        } else if (*ptr == ',' && !in_quotes) {
            /* End of field */
            *ptr = '\0';
            fields[field_count++] = field_start;
            field_start = ptr + 1;
            
            /* Skip whitespace after comma */
            while (*field_start && isspace((unsigned char)*field_start)) {
                field_start++;
            }
        }
        ptr++;
    }
    
    /* Add the last field */
    if (field_count < max_fields && *field_start) {
        fields[field_count++] = field_start;
    }
    
    return field_count;
}

/*!
 * @brief Parses the [display] section and populates the global display list.
 *
 * Each line is expected to provide nine comma-separated fields after the
 * '=' sign: driver_file, description, resolution, grabber_286, logo_code,
 * vdd_file, grabber_386, ega_sys, logo_data. Lines with fewer than nine
 * fields are rejected with a log message.
 */
void parse_display_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[512];
    char *equal_pos;
    char *temp;
    char display_name[100];
    char *fields[9]; /* driver_file, description, resolution, grabber_286, logo_code, vdd_file, grabber_386, ega_sys, logo_data */
    int field_count;
    unsigned int line_len;
    char driver_file[100];
    char description[256];
    char resolution[100];
    char grabber_286[100];
    char logo_code[100];
    char vdd_file[100];
    char grabber_386[100];
    char ega_sys[100];
    char logo_data[100];

    log_message("parse_display_section: Starting display section parsing");

    hSection = InfFindSection(g_hInf, "display");
    if (!hSection) {
        log_message("parse_display_section: No [display] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_display_section: Found [display] section with %d lines", line_count);

    /* Initialize display list */
    display_list_init();

    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;

        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';

        log_message("parse_display_section: Processing line: '%s'", line_copy);

        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;

        /* Find equal sign */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_display_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }

        /* Extract display name (before '=') */
        *equal_pos = '\0';
        strncpy(display_name, temp, sizeof(display_name) - 1);
        display_name[sizeof(display_name) - 1] = '\0';
        trim_string(display_name);

        /* Parse fields after '=' */
        temp = equal_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;

        /* Initialize fields */
        memset(fields, 0, sizeof(fields));
        field_count = parse_display_fields(temp, fields, 9);

        if (field_count < 9) {
            log_message("parse_display_section: WARNING - expected 9 fields, got %d in line: %s", field_count, line_copy);
            continue;
        }

        /* Process each field */
        driver_file[0] = '\0';
        description[0] = '\0';
        resolution[0] = '\0';
        grabber_286[0] = '\0';
        logo_code[0] = '\0';
        vdd_file[0] = '\0';
        grabber_386[0] = '\0';
        ega_sys[0] = '\0';
        logo_data[0] = '\0';

        /* Copy and trim each field */
        if (fields[0]) {
            strncpy(driver_file, fields[0], sizeof(driver_file) - 1);
            driver_file[sizeof(driver_file) - 1] = '\0';
            trim_string(driver_file);
        }
        if (fields[1]) {
            strncpy(description, fields[1], sizeof(description) - 1);
            description[sizeof(description) - 1] = '\0';
            trim_string(description);
        }
        if (fields[2]) {
            strncpy(resolution, fields[2], sizeof(resolution) - 1);
            resolution[sizeof(resolution) - 1] = '\0';
            trim_string(resolution);
        }
        if (fields[3]) {
            strncpy(grabber_286, fields[3], sizeof(grabber_286) - 1);
            grabber_286[sizeof(grabber_286) - 1] = '\0';
            trim_string(grabber_286);
        }
        if (fields[4]) {
            strncpy(logo_code, fields[4], sizeof(logo_code) - 1);
            logo_code[sizeof(logo_code) - 1] = '\0';
            trim_string(logo_code);
        }
        if (fields[5]) {
            strncpy(vdd_file, fields[5], sizeof(vdd_file) - 1);
            vdd_file[sizeof(vdd_file) - 1] = '\0';
            trim_string(vdd_file);
        }
        if (fields[6]) {
            strncpy(grabber_386, fields[6], sizeof(grabber_386) - 1);
            grabber_386[sizeof(grabber_386) - 1] = '\0';
            trim_string(grabber_386);
        }
        if (fields[7]) {
            strncpy(ega_sys, fields[7], sizeof(ega_sys) - 1);
            ega_sys[sizeof(ega_sys) - 1] = '\0';
            trim_string(ega_sys);
        }
        if (fields[8]) {
            strncpy(logo_data, fields[8], sizeof(logo_data) - 1);
            logo_data[sizeof(logo_data) - 1] = '\0';
            trim_string(logo_data);
        }

        log_message("parse_display_section: Parsed display '%s':", display_name);
        log_message("  driver_file: '%s'", driver_file);
        log_message("  description: '%s'", description);
        log_message("  resolution: '%s'", resolution);
        log_message("  grabber_286: '%s'", grabber_286);
        log_message("  logo_code: '%s'", logo_code);
        log_message("  vdd_file: '%s'", vdd_file);
        log_message("  grabber_386: '%s'", grabber_386);
        log_message("  ega_sys: '%s'", ega_sys);
        log_message("  logo_data: '%s'", logo_data);

        /* Add to display list - now uses far pointers internally */
        display_list_add(display_name, driver_file, description, resolution,
                        grabber_286, logo_code, vdd_file, grabber_386,
                        ega_sys, logo_data);
    }

    log_message("parse_display_section: Display section parsing completed");
}

/*!
 * @brief Parses the [pointing.device] section and populates the mouse list.
 *
 * Accepts lines with at least two fields (driver_file, description) and
 * up to four (adding vmd and dos_driver). Missing optional fields produce
 * NULL entries in the stored MouseEntry.
 */
void parse_mouse_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[512];
    char *equal_pos;
    char *temp;
    char mouse_name[100];
    char *fields[4]; /* driver_file, description, vmd, dos_driver */
    int field_count;
    unsigned int line_len;
    char driver_file[100];
    char description[256];
    char vmd[100];
    char dos_driver[100];
    log_message("parse_mouse_section: Starting mouse section parsing");
    hSection = InfFindSection(g_hInf, "pointing.device");
    if (!hSection) {
        log_message("parse_mouse_section: No [pointing.device] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_mouse_section: Found [pointing.device] section with %d lines", line_count);
    /* Initialize mouse list */
    mouse_list_init();
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';
        log_message("parse_mouse_section: Processing line: '%s'", line_copy);
        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;
        /* Find equal sign */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_mouse_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }
        /* Extract mouse name (before '=') */
        *equal_pos = '\0';
        strncpy(mouse_name, temp, sizeof(mouse_name) - 1);
        mouse_name[sizeof(mouse_name) - 1] = '\0';
        trim_string(mouse_name);
        /* Parse fields after '=' */
        temp = equal_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        /* Initialize fields */
        memset(fields, 0, sizeof(fields));
        field_count = parse_display_fields(temp, fields, 4);
        if (field_count < 2) {
            log_message("parse_mouse_section: WARNING - expected at least 2 fields, got %d in line: %s", field_count, line_copy);
            continue;
        }
        /* Process each field */
        driver_file[0] = '\0';
        description[0] = '\0';
        vmd[0] = '\0';
        dos_driver[0] = '\0';
        /* Copy and trim each field */
        if (fields[0]) {
            strncpy(driver_file, fields[0], sizeof(driver_file) - 1);
            driver_file[sizeof(driver_file) - 1] = '\0';
            trim_string(driver_file);
        }
        if (fields[1]) {
            strncpy(description, fields[1], sizeof(description) - 1);
            description[sizeof(description) - 1] = '\0';
            trim_string(description);
        }
        if (fields[2]) {
            strncpy(vmd, fields[2], sizeof(vmd) - 1);
            vmd[sizeof(vmd) - 1] = '\0';
            trim_string(vmd);
        }
        if (fields[3]) {
            strncpy(dos_driver, fields[3], sizeof(dos_driver) - 1);
            dos_driver[sizeof(dos_driver) - 1] = '\0';
            trim_string(dos_driver);
        }
        log_message("parse_mouse_section: Parsed mouse '%s':", mouse_name);
        log_message("  driver_file: '%s'", driver_file);
        log_message("  description: '%s'", description);
        log_message("  vmd: '%s'", vmd);
        log_message("  dos_driver: '%s'", dos_driver);
        /* Add to mouse list */
        mouse_list_add(mouse_name, driver_file, description, vmd, dos_driver);
    }
    log_message("parse_mouse_section: Mouse section parsing completed, found %d entries", mouse_list_count());
}

/*!
 * @brief Parses the [keyboard.types] section and populates the kbdtype list.
 *
 * Each line takes the form "type_key = \"description\", tableref" where
 * @c tableref is a key into [keyboard.tables] (e.g. "nodll" or "usadll"),
 * not a DLL filename. The reference is stored in the @c dll field of
 * KbdTypeEntry for later resolution through kbdtable_list_find().
 */
void parse_kbdtype_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[512];
    char *equal_pos;
    char *temp;
    char kbdtype_name[100];
    char *fields[2]; /* description, dll */
    int field_count;
    unsigned int line_len;
    char description[256];
    char dll[100];
    
    log_message("parse_kbdtype_section: Starting keyboard type section parsing");
    
    hSection = InfFindSection(g_hInf, "keyboard.types");
    if (!hSection) {
        log_message("parse_kbdtype_section: No [keyboard.types] section found");
        return;
    }
    
    line_count = InfGetLineCount(hSection);
    log_message("parse_kbdtype_section: Found [keyboard.types] section with %d lines", line_count);
    
    /* Initialize keyboard type list */
    kbdtype_list_init();
    
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        
        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';
        
        log_message("parse_kbdtype_section: Processing line: '%s'", line_copy);
        
        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;
        
        /* Find equal sign */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_kbdtype_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }
        
        /* Extract keyboard type name (before '=') */
        *equal_pos = '\0';
        strncpy(kbdtype_name, temp, sizeof(kbdtype_name) - 1);
        kbdtype_name[sizeof(kbdtype_name) - 1] = '\0';
        trim_string(kbdtype_name);
        
        /* Parse fields after '=' */
        temp = equal_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        
        /* Initialize fields */
        memset(fields, 0, sizeof(fields));
        field_count = parse_display_fields(temp, fields, 2);
        
        if (field_count < 1) {
            log_message("parse_kbdtype_section: WARNING - expected at least 1 field, got %d in line: %s", field_count, line_copy);
            continue;
        }
        
        /* Process each field */
        description[0] = '\0';
        dll[0] = '\0';
        
        /* Copy and trim each field */
        if (fields[0]) {
            strncpy(description, fields[0], sizeof(description) - 1);
            description[sizeof(description) - 1] = '\0';
            trim_string(description);
        }
        
        if (fields[1]) {
            strncpy(dll, fields[1], sizeof(dll) - 1);
            dll[sizeof(dll) - 1] = '\0';
            trim_string(dll);
        }
        
        log_message("parse_kbdtype_section: Parsed keyboard type '%s':", kbdtype_name);
        log_message("  description: '%s'", description);
        log_message("  dll: '%s'", dll);
        
        /* Add to keyboard type list */
        kbdtype_list_add(kbdtype_name, description, dll);
    }
    
    log_message("parse_kbdtype_section: Keyboard type section parsing completed, found %d entries", kbdtype_list_count());
}

/*!
 * @brief Parses the [keyboard.tables] section and populates the kbdtable list.
 *
 * Each line takes the form "table_key = [disk:]file, \"description\""
 * (the same grammar as [language]). The disk prefix is retained in the
 * stored @c dll field and must be stripped by callers before use.
 */
void parse_kbdlay_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[512];
    char *equal_pos;
    char *temp;
    char kbdtable_name[100];
    char *fields[2]; /* dll, description */
    int field_count;
    unsigned int line_len;
    char dll[100];
    char description[256];
    
    log_message("parse_kbdlay_section: Starting keyboard table section parsing");
    
    hSection = InfFindSection(g_hInf, "keyboard.tables");
    if (!hSection) {
        log_message("parse_kbdlay_section: No [keyboard.tables] section found");
        return;
    }
    
    line_count = InfGetLineCount(hSection);
    log_message("parse_kbdlay_section: Found [keyboard.tables] section with %d lines", line_count);
    
    /* Initialize keyboard table list */
    kbdtable_list_init();
    
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        
        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';
        
        log_message("parse_kbdlay_section: Processing line: '%s'", line_copy);
        
        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;
        
        /* Find equal sign */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_kbdlay_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }
        
        /* Extract keyboard table name (before '=') */
        *equal_pos = '\0';
        strncpy(kbdtable_name, temp, sizeof(kbdtable_name) - 1);
        kbdtable_name[sizeof(kbdtable_name) - 1] = '\0';
        trim_string(kbdtable_name);
        
        /* Parse fields after '=' */
        temp = equal_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        
        /* Initialize fields */
        memset(fields, 0, sizeof(fields));
        field_count = parse_display_fields(temp, fields, 2);
        
        if (field_count < 1) {
            log_message("parse_kbdlay_section: WARNING - expected at least 1 field, got %d in line: %s", field_count, line_copy);
            continue;
        }
        
        /* Process each field */
        dll[0] = '\0';
        description[0] = '\0';
        
        /* Copy and trim each field */
        if (fields[0]) {
            strncpy(dll, fields[0], sizeof(dll) - 1);
            dll[sizeof(dll) - 1] = '\0';
            trim_string(dll);
        }
        
        if (fields[1]) {
            strncpy(description, fields[1], sizeof(description) - 1);
            description[sizeof(description) - 1] = '\0';
            trim_string(description);
        }
        
        log_message("parse_kbdlay_section: Parsed keyboard table '%s':", kbdtable_name);
        log_message("  dll: '%s'", dll);
        log_message("  description: '%s'", description);
        
        /* Add to keyboard table list */
        kbdtable_list_add(kbdtable_name, dll, description);
    }
    
    log_message("parse_kbdlay_section: Keyboard table section parsing completed, found %d entries", kbdtable_list_count());
}

/*!
 * @brief Parses the [language] section using InfParseLanguageLine.
 *
 * Delegates per-line parsing to the setupinf library, then copies the
 * resulting far strings into near buffers before passing them to
 * language_list_add(). InfFreeLanguageEntry() releases each temporary
 * entry after use.
 */
void parse_language_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    LANGUAGE_ENTRY entry;
    log_message("parse_language_section: Starting language section parsing");
    hSection = InfFindSection(g_hInf, "language");
    if (!hSection) {
        log_message("parse_language_section: No [language] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_language_section: Found [language] section with %d lines", line_count);
    /* Initialize language list */
    language_list_init();
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        if (InfParseLanguageLine(far_line, &entry)) {
            char near_code[64];
            char near_file[128];
            char near_desc[256];
            unsigned int len;

            /* Copy code */
            if (entry.code) {
                len = _fstrlen(entry.code);
                if (len >= sizeof(near_code)) len = sizeof(near_code) - 1;
                _fstrncpy(near_code, entry.code, len);
                near_code[len] = '\0';
            } else {
                near_code[0] = '\0';
            }

            /* Copy file */
            if (entry.file) {
                len = _fstrlen(entry.file);
                if (len >= sizeof(near_file)) len = sizeof(near_file) - 1;
                _fstrncpy(near_file, entry.file, len);
                near_file[len] = '\0';
            } else {
                near_file[0] = '\0';
            }

            /* Copy description */
            if (entry.description) {
                len = _fstrlen(entry.description);
                if (len >= sizeof(near_desc)) len = sizeof(near_desc) - 1;
                _fstrncpy(near_desc, entry.description, len);
                near_desc[len] = '\0';
            } else {
                near_desc[0] = '\0';
            }

            log_message("parse_language_section: Parsed language '%s':", near_code);
            log_message("  disk: %d", entry.disk);
            log_message("  file: '%s'", near_file);
            log_message("  description: '%s'", near_desc);

            language_list_add(near_code, near_file, near_desc);
            InfFreeLanguageEntry(&entry);
        }
    }
    log_message("parse_language_section: Language section parsing completed, found %d entries", language_list_count());
}

/*!
 * @brief Parses the [network] section and populates the network list.
 *
 * Accepts up to twenty fields per line: driver_file, description,
 * help_file, opt_file, winini_sect_name, sysini_sect_name, followed by
 * up to MAX_VDD_COUNT variable VDD drivers. Lines with fewer than two
 * fields are rejected.
 */
void parse_network_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[512];
    char *equal_pos;
    char *temp;
    char network_name[100];
    char *fields[20]; /* Increased field count to accommodate variable VDDs */
    int field_count;
    unsigned int line_len;
    char driver_file[100];
    char description[256];
    char help_file[100];
    char opt_file[100];
    char winini_sect_name[100];
    char sysini_sect_name[100];
    char *vdd_array[MAX_VDD_COUNT]; /* Array for VDD drivers */
    int vdd_count = 0;
    int j;
    log_message("parse_network_section: Starting network section parsing");
    hSection = InfFindSection(g_hInf, "network");
    if (!hSection) {
        log_message("parse_network_section: No [network] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_network_section: Found [network] section with %d lines", line_count);
    /* Initialize network list */
    network_list_init();
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        /* Safely copy far string to near buffer */
        line_len = _fstrlen(far_line);
        if (line_len >= sizeof(line_copy)) {
            line_len = sizeof(line_copy) - 1;
        }
        _fstrncpy(line_copy, far_line, line_len);
        line_copy[line_len] = '\0';
        log_message("parse_network_section: Processing line: '%s'", line_copy);
        /* Skip empty lines and comments */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        if (*temp == '\0' || *temp == ';') continue;
        /* Find equal sign */
        equal_pos = strchr(temp, '=');
        if (!equal_pos) {
            log_message("parse_network_section: WARNING - no '=' found in line: %s", line_copy);
            continue;
        }
        /* Extract network name (before '=') */
        *equal_pos = '\0';
        strncpy(network_name, temp, sizeof(network_name) - 1);
        network_name[sizeof(network_name) - 1] = '\0';
        trim_string(network_name);
        /* Parse fields after '=' */
        temp = equal_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        /* Initialize fields */
        memset(fields, 0, sizeof(fields));
        field_count = parse_display_fields(temp, fields, 20); /* Increased to 20 fields */
        if (field_count < 2) {
            log_message("parse_network_section: WARNING - expected at least 2 fields, got %d in line: %s", field_count, line_copy);
            continue;
        }
        /* Process each field */
        driver_file[0] = '\0';
        description[0] = '\0';
        help_file[0] = '\0';
        opt_file[0] = '\0';
        winini_sect_name[0] = '\0';
        sysini_sect_name[0] = '\0';
        /* Clear VDD array */
        memset(vdd_array, 0, sizeof(vdd_array));
        vdd_count = 0;
        /* Copy and trim each field */
        if (fields[0]) {
            strncpy(driver_file, fields[0], sizeof(driver_file) - 1);
            driver_file[sizeof(driver_file) - 1] = '\0';
            trim_string(driver_file);
        }
        if (fields[1]) {
            strncpy(description, fields[1], sizeof(description) - 1);
            description[sizeof(description) - 1] = '\0';
            trim_string(description);
        }
        if (fields[2]) {
            strncpy(help_file, fields[2], sizeof(help_file) - 1);
            help_file[sizeof(help_file) - 1] = '\0';
            trim_string(help_file);
        }
        if (fields[3]) {
            strncpy(opt_file, fields[3], sizeof(opt_file) - 1);
            opt_file[sizeof(opt_file) - 1] = '\0';
            trim_string(opt_file);
        }
        if (fields[4]) {
            strncpy(winini_sect_name, fields[4], sizeof(winini_sect_name) - 1);
            winini_sect_name[sizeof(winini_sect_name) - 1] = '\0';
            trim_string(winini_sect_name);
        }
        if (fields[5]) {
            strncpy(sysini_sect_name, fields[5], sizeof(sysini_sect_name) - 1);
            sysini_sect_name[sizeof(sysini_sect_name) - 1] = '\0';
            trim_string(sysini_sect_name);
        }
        /* Process VDD fields (fields 6 and beyond) */
        for (j = 6; j < field_count && vdd_count < MAX_VDD_COUNT; j++) {
            if (fields[j] && fields[j][0] != '\0') {
                char vdd_temp[100];
                strncpy(vdd_temp, fields[j], sizeof(vdd_temp) - 1);
                vdd_temp[sizeof(vdd_temp) - 1] = '\0';
                trim_string(vdd_temp);
                if (strlen(vdd_temp) > 0) {
                    vdd_array[vdd_count] = (char*)malloc(strlen(vdd_temp) + 1);
                    if (vdd_array[vdd_count]) {
                        strcpy(vdd_array[vdd_count], vdd_temp);
                        vdd_count++;
                    }
                }
            }
        }
        log_message("parse_network_section: Parsed network '%s':", network_name);
        log_message("  driver_file: '%s'", driver_file);
        log_message("  description: '%s'", description);
        log_message("  help_file: '%s'", help_file);
        log_message("  opt_file: '%s'", opt_file);
        log_message("  winini_sect_name: '%s'", winini_sect_name);
        log_message("  sysini_sect_name: '%s'", sysini_sect_name);
        log_message("  vdd_count: %d", vdd_count);
        for (j = 0; j < vdd_count; j++) {
            log_message("  vdd[%d]: '%s'", j, vdd_array[j]);
        }
        /* Add to network list */
        network_list_add(network_name, driver_file, description, help_file, opt_file,
                        winini_sect_name, sysini_sect_name, vdd_array, vdd_count);
        /* Free temporary VDD array memory */
        for (j = 0; j < vdd_count; j++) {
            if (vdd_array[j]) free(vdd_array[j]);
        }
    }
    log_message("parse_network_section: Network section parsing completed, found %d entries", network_list_count());
}

/*!
 * @brief Parses the [data] section into the global g_data structure.
 *
 * Releases any previous contents, then feeds every section line to
 * InfParseDataLine(). Indented comment lines and orphan comment
 * continuations are rejected by the parser, so the inflated line count
 * reported by InfGetLineCount() does not affect the result.
 */
void parse_data_section(void) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    int applied;

    log_message("parse_data_section: Starting data section parsing");

    InfFreeDataEntry(&g_data);

    hSection = InfFindSection(g_hInf, "data");
    if (!hSection) {
        log_message("parse_data_section: No [data] section found");
        return;
    }
    line_count = InfGetLineCount(hSection);
    log_message("parse_data_section: Found [data] section with %d lines", line_count);

    applied = 0;
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) continue;
        if (InfParseDataLine(far_line, &g_data)) {
            applied++;
        }
    }

    log_message("parse_data_section: Applied %d keys", applied);
    log_message("  neededspace386: %ld", g_data.neededspace386);
    log_message("  neededspace286: %ld", g_data.neededspace286);
    log_message("  neededspaceNet: %ld", g_data.neededspace_net);
    log_message("  defxlat: %d", g_data.defxlat);
    log_message("  startup: '%Fs'", g_data.startup ? g_data.startup : "");
    log_message("  defdir: '%Fs'", g_data.defdir ? g_data.defdir : "");
    log_message("  shortname: '%Fs'", g_data.shortname ? g_data.shortname : "");
    log_message("  welcome: '%Fs'", g_data.welcome ? g_data.welcome : "");
    log_message("  deflang: '%Fs'", g_data.deflang ? g_data.deflang : "");
    log_message("  defkeydll: '%Fs'", g_data.defkeydll ? g_data.defkeydll : "");
    log_message("  exec: '%Fs'", g_data.exec ? g_data.exec : "");
    log_message("  execcmd: '%Fs'", g_data.execcmd ? g_data.execcmd : "");
    log_message("  2xlogodata: disk %d, file '%Fs'",
                g_data.logodata_2x_disk,
                g_data.logodata_2x_file ? g_data.logodata_2x_file : "");
    log_message("  readme: '%Fs'", g_data.readme ? g_data.readme : "");
    log_message("parse_data_section: Data section parsing completed");
}

/*!
 * @brief Applies [data] defaults to the global setup configuration.
 *
 * Copies defdir into windowsDir and derives systemDir and tempDir from it.
 * Must run after parse_data_section() and before setup_directory_menu(),
 * so the INF value becomes the default the user is offered. The drive-letter
 * colon in defdir is preserved; remove_disk_prefix() is deliberately not used.
 */
void apply_data_defaults(void) {
    char near_dir[MAX_PATH];
    unsigned int len;

    if (!g_data.defdir) {
        log_message("apply_data_defaults: No defdir, keeping built-in defaults");
        return;
    }

    len = _fstrlen(g_data.defdir);
    if (len >= sizeof(near_dir)) len = sizeof(near_dir) - 1;
    _fstrncpy(near_dir, g_data.defdir, len);
    near_dir[len] = '\0';

    strcpy(g_config.windowsDir, near_dir);
    sprintf(g_config.systemDir, "%s\\SYSTEM", g_config.windowsDir);
    sprintf(g_config.tempDir, "%s\\TEMP", g_config.windowsDir);

    log_message("apply_data_defaults: windowsDir = %s", g_config.windowsDir);
}

/*!
 * @brief Orchestrates the full INF pre-parsing pass.
 *
 * Parses [data] first (other stages depend on its defaults), then
 * processes [disks], [machine], [display], [pointing.device],
 * [keyboard.types], [keyboard.tables], [language] and [network] in
 * order. Called from main() immediately after InfOpen().
 */
void preparse_inf_file() {
    log_message("preparse_inf_file: Starting INF file pre-parsing");
    
    log_message("preparse_inf_file: Using INF file: %s", g_config.inf_filename);

    /* Diagnostic: check if INF handle is valid */
    if (!g_hInf) {
        log_message("preparse_inf_file: ERROR - g_hInf is NULL!");
        return;
    }
    
    /* Diagnostic: try to find any section */
    {
        LPINF_SECTION test_section = InfFindSection(g_hInf, "data");
        if (test_section) {
            int line_count = InfGetLineCount(test_section);
            log_message("preparse_inf_file: [data] section found with %d lines", line_count);
            if (line_count > 0) {
                LPCSTR first_line = InfGetLine(test_section, 0);
                if (first_line) {
                    char near_line[256];
                    unsigned int len = _fstrlen(first_line);
                    if (len >= sizeof(near_line)) len = sizeof(near_line) - 1;
                    _fstrncpy(near_line, first_line, len);
                    near_line[len] = '\0';
                    log_message("preparse_inf_file: First line of [data]: '%s'", near_line);
                }
            }
        } else {
            log_message("preparse_inf_file: WARNING - [data] section NOT found via InfFindSection");
            
            /* Try case-insensitive search */
            test_section = InfFindSection(g_hInf, "Data");
            if (test_section) {
                log_message("preparse_inf_file: Found [Data] with capital D!");
            } else {
                log_message("preparse_inf_file: [Data] also not found");
            }
        }
    }

    /* Parse data section first - other stages depend on its defaults */
    parse_data_section();
    apply_data_defaults();
    
    /* Parse disks section */
    parse_disks_section();
    
    /* Parse machine section */
    parse_machine_section();
    
    /* Parse display section */
    parse_display_section();
    
    /* Parse mouse section */
    parse_mouse_section();
    
    /* Parse keyboard type section */
    parse_kbdtype_section();
    
    /* Parse keyboard table section */
    parse_kbdlay_section();
    
    /* Parse language section */
    parse_language_section();
    
    /* NEW: Parse network section */
    parse_network_section();
    
    log_message("preparse_inf_file: INF file pre-parsing completed");
}

/*!
 * @brief Decides whether a file-copy line should be included.
 *
 * The special condition "Net" is honoured only during administrative
 * setup. Any other condition string is matched against the currently
 * selected network name. Empty or NULL conditions always pass.
 *
 * @param[in] condition Far condition string from the INF line.
 * @return 1 to copy the file, 0 to skip it.
 * @retval 1 No condition, or the condition matches the active setup mode.
 * @retval 0 The condition is present but does not match.
 */
static int should_copy_file(const char far *condition) {
    unsigned int cond_len;
    char *near_condition;
    int result;

    if (condition == NULL || condition[0] == '\0') {
        return 1; /* No condition - always copy */
    }
    
    /* Convert far condition to near string for comparison */
    cond_len = _fstrlen(condition);
    near_condition = (char*)malloc(cond_len + 1);
    if (near_condition) {
        _fstrcpy(near_condition, condition);
    } else {
        return 0; /* Out of memory - skip file */
    }
    
    result = 0;
    
    if (strcmp(near_condition, "Net") == 0) {
        /* Copy only for administrative setup */
        result = g_config.admin_setup;
        log_message("File condition 'Net': copying only for admin setup (admin_setup=%d)", g_config.admin_setup);
    } else {
        /* Copy if condition matches selected network */
        result = (strcmp(near_condition, g_config.selected_network) == 0);
        log_message("File condition '%s': copying only for network '%s' (selected_network=%s)", 
                   near_condition, near_condition, g_config.selected_network);
    }
    
    free(near_condition);
    return result;
}

/*!
 * @brief Splits a file-copy section line into source and condition fields.
 *
 * Lines follow the form "source,condition" or just "source". When a
 * comma is present, the text before it becomes the source and the text
 * after it the condition. Both output buffers are always NUL-terminated;
 * an empty source or condition yields an empty string rather than NULL.
 *
 * @param[in]  line      Raw line from a file-copy section.
 * @param[out] source    Buffer to receive the source field.
 * @param[out] condition Buffer to receive the condition field.
 */
static void parse_file_copy_line(const char* line, char* source, char* condition) {
    char line_copy[256];
    char *comma_pos;
    char *temp;
    char *end_ptr;
    
    source[0] = '\0';
    condition[0] = '\0';
    
    if (!line || strlen(line) == 0) return;
    
    /* Make a working copy */
    strncpy(line_copy, line, sizeof(line_copy) - 1);
    line_copy[sizeof(line_copy) - 1] = '\0';
    
    /* Skip empty lines and comments */
    temp = line_copy;
    while (*temp && isspace((unsigned char)*temp)) temp++;
    if (*temp == '\0' || *temp == ';') return;
    
    /* Trim the line */
    end_ptr = line_copy + strlen(line_copy) - 1;
    while (end_ptr > line_copy && isspace((unsigned char)*end_ptr)) {
        *end_ptr = '\0';
        end_ptr--;
    }
    
    /* Find comma separator for condition */
    comma_pos = strchr(line_copy, ',');
    
    if (comma_pos) {
        /* Split into source and condition */
        *comma_pos = '\0';
        
        /* Trim source part */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        end_ptr = temp + strlen(temp) - 1;
        while (end_ptr > temp && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        strcpy(source, temp);
        
        /* Trim condition part */
        temp = comma_pos + 1;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        end_ptr = temp + strlen(temp) - 1;
        while (end_ptr > temp && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        strcpy(condition, temp);
    } else {
        /* No condition - just source */
        temp = line_copy;
        while (*temp && isspace((unsigned char)*temp)) temp++;
        end_ptr = temp + strlen(temp) - 1;
        while (end_ptr > temp && isspace((unsigned char)*end_ptr)) {
            *end_ptr = '\0';
            end_ptr--;
        }
        strcpy(source, temp);
    }
}

/*!
 * @brief Adds the setup executable and INF file to the file-copy list.
 *
 * Registers SETUP.EXE as a disk-1 source and the loaded INF file as a
 * pseudo-disk (-1) with its full source path, both targeting the
 * appropriate installation directories.
 */
void add_setup_files() {
    log_message("add_setup_files: Adding setup files to copy list");
    
    /* Add SETUP.EXE file - disk 1 */
    file_list_add_entry('1', "SETUP.EXE", g_config.windowsDir, "SETUP.EXE");
    
    /* Add INF file - pseudo disk -1 with full source path */
    file_list_add_entry(-1, g_config.inf_filename, g_config.systemDir, "SETUP.INF");
    
    log_message("add_setup_files: Setup files added to copy list");
}

/*!
 * @brief Populates the file-copy list from a named INF section.
 *
 * Iterates every line of the section, evaluates per-line conditions via
 * should_copy_file(), strips the disk prefix from source and destination
 * names, and adds surviving entries to the global file list.
 *
 * @param[in] section_name INF section name without brackets.
 * @param[in] dest_dir     Target directory for copied files.
 */
void add_section_files(const char* section_name, const char* dest_dir) {
    LPINF_SECTION hSection;
    LPCSTR far_line;
    int line_count;
    int i;
    char line_copy[256];
    char source[256];
    char condition[256];
    char filename_only[256];
    char dest_filename[256];
    char disk_char;
    unsigned int line_len;
    hSection = InfFindSection(g_hInf, section_name);
    if (hSection) {
        line_count = InfGetLineCount(hSection);
        log_message("add_section_files: Adding files from [%s] section to %s directory", section_name, dest_dir);
        for (i = 0; i < line_count; i++) {
            far_line = InfGetLine(hSection, i);
            if (!far_line) continue;
            /* Parse the line for file copy sections */
            source[0] = '\0';
            condition[0] = '\0';
            /* Safely copy far string to near buffer */
            line_len = _fstrlen(far_line);
            if (line_len >= sizeof(line_copy)) {
                line_len = sizeof(line_copy) - 1;
            }
            _fstrncpy(line_copy, far_line, line_len);
            line_copy[line_len] = '\0';
            parse_file_copy_line(line_copy, source, condition);
            if (source[0] != '\0') {
                /* Check condition */
                if (condition[0] != '\0' && !should_copy_file((const char far*)condition)) {
                    log_message("add_section_files: Skipping file due to condition '%s': %s", condition, source);
                    continue; /* Skip file due to condition */
                }
                /* Extract disk number and filename from source */
                disk_char = '1'; /* Default disk */
                strcpy(filename_only, source);
                strcpy(dest_filename, source);
                /* Remove disk prefix from source and destination names */
                remove_disk_prefix(filename_only);
                remove_disk_prefix(dest_filename);
                /* Extract actual disk number if present */
                if (strchr(source, ':') != NULL) {
                    disk_char = source[0];
                    if (disk_char < '0' || disk_char > '9') {
                        disk_char = '1'; /* Invalid disk, use default */
                    }
                }
                /* Add to file list */
                file_list_add_entry(disk_char, filename_only, dest_dir, dest_filename);
                log_message("add_section_files: Added file - disk: %c, source: '%s', dest: '%s'",
                            disk_char, filename_only, dest_filename);
            }
        }
    } else {
        log_message("add_section_files: Warning: [%s] section not found in INF file", section_name);
    }
}

/*!
 * @brief Builds the master file-copy list for the installation phase.
 *
 * Adds the setup executable and INF file via add_setup_files(), then
 * walks [windows.system], [windows], and on 386 CPUs also
 * [windows.system.386] via add_section_files(). Finishes by dumping the
 * resulting file list to the log for diagnostics.
 */
void parse_inf_file() {
    log_message("parse_inf_file: Starting INF file parsing");
    
    /* Add setup files to copy list */
    add_setup_files();
    
    /* Add files from windows.system section */
    add_section_files("windows.system", g_config.systemDir);
    
    /* Add files from windows section */
    add_section_files("windows", g_config.windowsDir);
    
    /* Add CPU-specific sections for 386 */
    if (g_config.cpu_type == 2) { /* CPU_386 */
        add_section_files("windows.system.386", g_config.systemDir);
    } else {
        /* Skip windows.system.386 section for non-386 CPU */
        log_message("parse_inf_file: Not 386 CPU, skipping windows.system.386 section");
    }
    
    /* Dump file list contents for verification */
    file_list_dump();
    
    log_message("parse_inf_file: INF file parsing completed");
}
