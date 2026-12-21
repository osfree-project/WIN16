/*!
 * @file setup_core.c
 * @brief Core Stage 1 setup orchestration and configuration services.
 *
 * Implements global configuration initialization, AUTOEXEC.BAT and
 * CONFIG.SYS updates, setup-mode and disk-space checks, initial INI-file
 * creation, machine selection, and placeholders for file copying and
 * network selection.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <conio.h>
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <malloc.h>
#include <dos.h>
#include <stdarg.h>
#include <process.h>
#include "ui.h"
#include "setup_core.h"
#include "inf_parser.h"
#include "file_utils.h"
#include "resources.h"
#include "log.h"
#include "dialog.h"
#include "machine_list.h"
#include "inf_data.h"
#include "kbdtype_list.h"
#include "kbdtable_list.h"
#include "file_list.h"
#include "disk_list.h"
#include "display_list.h"
#include "screens.h"

/*!
 * @brief Global setup configuration shared by all Stage 1 modules.
 *
 * Holds installation directories, source path, log file, CPU type,
 * setup mode, INF filename, selected network, command-line flags, and
 * machine selection. Initialized by setup_config_init().
 */
SetupConfig g_config;

/*!
 * @brief Global handle to the loaded INF file via setupinf API.
 *
 * Opened by InfOpen() in main(), used by all INF-reading functions,
 * closed by InfClearAllCache() and InfClose() in free_resources().
 */
HINF g_hInf = NULL;

/*!
 * @brief Parses one raw INF section line into key, value, and condition.
 *
 * Supports "key=value", "key,value,condition", and bare-key lines.
 * The input line is copied into a local buffer; leading and trailing
 * whitespace is trimmed, and surrounding double quotes are removed from
 * values. Empty lines and comment lines starting with ';' produce NULL
 * outputs.
 *
 * @param[in] line Raw line to parse.
 * @param[out] key Parsed key pointer, or NULL for empty/comment lines.
 * @param[out] value Parsed value pointer, or NULL for empty/comment lines.
 * @param[out] condition Parsed condition pointer, or NULL when absent.
 *
 * @warning The returned pointers refer to a local automatic buffer and
 *          are not valid after this function returns.
 */
static void parse_section_line(const char* line, char** key, char** value, char** condition)
{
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
    
    equal_sign = strchr(line_copy, '=');
    comma_pos = strchr(line_copy, ',');
    
    if (equal_sign) {
        /* key = value format */
        *equal_sign = '\0';
        *key = line_copy;
        *value = equal_sign + 1;
        
        /* Trim key and value */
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
        
        /* Remove quotes from value if present */
        if ((*value)[0] == '"' && (*value)[strlen(*value)-1] == '"') {
            memmove(*value, *value + 1, strlen(*value) - 2);
            (*value)[strlen(*value) - 2] = '\0';
        }
    }
    else if (comma_pos) {
        /* key, value, condition format */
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
        
        /* Trim all parts */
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
        /* Simple key-only format */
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

/*!
 * @brief Initializes the global configuration with default values.
 *
 * Sets default Windows, SYSTEM, and TEMP directories, log file, CPU
 * type, setup mode, network selection, command-line flags, and machine
 * selection state.
 */
void setup_config_init() {
    strcpy(g_config.windowsDir, "C:\\WINDOWS");
    strcpy(g_config.systemDir, "C:\\WINDOWS\\SYSTEM");
    strcpy(g_config.tempDir, "C:\\WINDOWS\\TEMP");
    strcpy(g_config.sourcePath, "");
    strcpy(g_config.logFile, "SETUP.LOG");
    g_config.cpu_type = 0; /* CPU_8086 */
    g_config.setupMode = 0;
    strcpy(g_config.inf_filename, "");
    strcpy(g_config.selected_network, "nonet");
    g_config.network_installed = 0;
    
    /* Initialize command line flags */
    g_config.ignore_autodetect = 0;
    g_config.network_setup = 0;
    g_config.admin_setup = 0;
    g_config.monochrome_setup = 0;
    g_config.scan_incompatible = 0;
    g_config.batch_file[0] = '\0';
    
    /* Initialize machine selection */
    g_config.selected_machine = -1;
    g_config.machine_name[0] = '\0';
}

/*!
 * @brief Copies a file with upgrade-mode version checking.
 *
 * In new-installation mode (@p setupMode == 0), copies unconditionally.
 * In upgrade mode, copies when the destination does not exist or when
 * the source is newer than the destination.
 *
 * @param[in] source Source file path.
 * @param[in] dest Destination file path.
 * @param[in] setupMode Setup mode: 0 for new installation, non-zero for upgrade.
 * @return Copy result.
 * @retval 1 File was copied successfully or intentionally skipped.
 * @retval 0 Copy failed.
 */
int copy_file_with_version_check(const char *source, const char *dest, int setupMode) {
    /* If it's a new installation, always copy */
    if (setupMode == 0) {
        return expand_file(source, dest);
    }
    /* For upgrade mode, check if destination exists */
    if (!file_exists(dest)) {
        log_message("New file in upgrade: %s", dest);
        return expand_file(source, dest);
    }
    /* Check if source is newer than destination */
    if (is_source_file_newer(source, dest)) {
        log_message("Upgrading file (source is newer): %s", dest);
        return expand_file(source, dest);
    } else {
        log_message("Skipping file (destination is newer or same): %s", dest);
        return 1; /* Skip copying but return success */
    }
}

/*!
 * @brief Appends required environment-variable updates to AUTOEXEC.BAT.
 *
 * Searches C:, A:, and B: for AUTOEXEC.BAT. Adds PATH, TEMP, and WINDIR
 * entries only when equivalent text is not already present.
 */
void update_autoexec_bat() {
    FILE *autoexec;
    char autoexec_path[80];
    char line[256];
    int path_updated = 0;
    int temp_updated = 0;
    int windir_updated = 0;
    int i;
    
    /* Try multiple possible locations for AUTOEXEC.BAT */
    const char* possible_paths[] = {
        "C:\\AUTOEXEC.BAT",
        "A:\\AUTOEXEC.BAT", 
        "B:\\AUTOEXEC.BAT",
        NULL
    };
    
    for (i = 0; possible_paths[i] != NULL; i++) {
        if (file_exists(possible_paths[i])) {
            strcpy(autoexec_path, possible_paths[i]);
            break;
        }
    }
    
    if (possible_paths[i] == NULL) {
        strcpy(autoexec_path, "C:\\AUTOEXEC.BAT");
    }
    
    /* First check if updates are already present */
    autoexec = fopen(autoexec_path, "rt");
    if (autoexec) {
        while (fgets(line, sizeof(line), autoexec)) {
            if (strstr(line, g_config.windowsDir)) path_updated = 1;
            if (strstr(line, "TEMP=") && strstr(line, g_config.tempDir)) temp_updated = 1;
            if (strstr(line, "WINDIR=") && strstr(line, g_config.windowsDir)) windir_updated = 1;
        }
        fclose(autoexec);
    }
    
    autoexec = fopen(autoexec_path, "at");
    if (autoexec) {
        log_message("Updating AUTOEXEC.BAT at %s", autoexec_path);
        
        if (!path_updated) {
            fprintf(autoexec, "\nSET PATH=%%PATH%%;%s;%s\n", g_config.windowsDir, g_config.systemDir);
        }
        if (!temp_updated) {
            fprintf(autoexec, "SET TEMP=%s\n", g_config.tempDir);
        }
        if (!windir_updated) {
            fprintf(autoexec, "SET WINDIR=%s\n", g_config.windowsDir);
        }
        
        fclose(autoexec);
    } else {
        log_message("Warning: Cannot open AUTOEXEC.BAT for update at %s", autoexec_path);
    }
}

/*!
 * @brief Appends required system directives to CONFIG.SYS.
 *
 * Searches C:, A:, and B: for CONFIG.SYS. Adds FILES=30, BUFFERS=20,
 * and STACKS=9,256 only when corresponding lines are not already present.
 */
void update_config_sys(void) {
    FILE *config;
    char config_path[80];
    char line[256];
    int files_updated = 0;
    int buffers_updated = 0;
    int stacks_updated = 0;
    int i;
    
    /* Try multiple possible locations for CONFIG.SYS */
    const char* possible_paths[] = {
        "C:\\CONFIG.SYS",
        "A:\\CONFIG.SYS",
        "B:\\CONFIG.SYS",
        NULL
    };
    
    for (i = 0; possible_paths[i] != NULL; i++) {
        if (file_exists(possible_paths[i])) {
            strcpy(config_path, possible_paths[i]);
            break;
        }
    }
    
    if (possible_paths[i] == NULL) {
        strcpy(config_path, "C:\\CONFIG.SYS");
    }
    
    /* First check if updates are already present */
    config = fopen(config_path, "rt");
    if (config) {
        while (fgets(line, sizeof(line), config)) {
            if (strstr(line, "FILES=")) files_updated = 1;
            if (strstr(line, "BUFFERS=")) buffers_updated = 1;
            if (strstr(line, "STACKS=")) stacks_updated = 1;
        }
        fclose(config);
    }
    
    config = fopen(config_path, "at");
    if (config) {
        log_message("Updating CONFIG.SYS at %s", config_path);
        
        if (!files_updated) {
            fprintf(config, "\nFILES=30\n");
        }
        if (!buffers_updated) {
            fprintf(config, "BUFFERS=20\n");
        }
        if (!stacks_updated) {
            fprintf(config, "STACKS=9,256\n");
        }
        
        fclose(config);
    } else {
        log_message("Warning: Cannot open CONFIG.SYS for update at %s", config_path);
    }
}

/*!
 * @brief Creates the Windows and SYSTEM installation directories.
 *
 * The TEMP directory is intentionally not created here; it is created
 * when needed.
 */
void setup_directories() {
    log_message("Creating directories: %s, %s", g_config.windowsDir, g_config.systemDir);
    create_directory(g_config.windowsDir);
    create_directory(g_config.systemDir);
    /* Don't create TEMP directory here - it will be created when needed */
}

/*!
 * @brief Detects whether Setup is performing a new installation or upgrade.
 *
 * Looks for the startup program named by [data].startup, then for WIN.INI,
 * inside the target Windows directory. Sets setupMode to upgrade when
 * either is present, otherwise to new installation. Falls back to WIN.COM
 * when [data] supplies no startup value.
 */
void detect_setup_mode() {
    char win_com_path[80];
    char win_ini_path[80];
    char near_startup[80];
    unsigned int len;

    log_message("Checking setup mode for directory: %s", g_config.windowsDir);

    if (g_data.startup && g_data.startup[0] != '\0') {
        len = _fstrlen(g_data.startup);
        if (len >= sizeof(near_startup)) len = sizeof(near_startup) - 1;
        _fstrncpy(near_startup, g_data.startup, len);
        near_startup[len] = '\0';
    } else {
        strcpy(near_startup, "WIN.COM");
    }

    if (file_exists(g_config.windowsDir)) {
        /* Check for WIN.COM first */
        sprintf(win_com_path, "%s\\%s", g_config.windowsDir, near_startup);
        if (file_exists(win_com_path)) {
            g_config.setupMode = 1; /* Upgrade mode */
            log_message("Setup mode: Upgrade (WIN.COM exists)");
            return;
        }

        /* Also check for WIN.INI as backup */
        sprintf(win_ini_path, "%s\\WIN.INI", g_config.windowsDir);
        if (file_exists(win_ini_path)) {
            g_config.setupMode = 1; /* Upgrade mode */
            log_message("Setup mode: Upgrade (WIN.INI exists)");
            return;
        }

        /* Directory exists but no Janus files found */
        g_config.setupMode = 0; /* New installation */
        log_message("Setup mode: New installation (Janus directory exists but no Janus files found)");
    } else {
        g_config.setupMode = 0; /* New installation */
        log_message("Setup mode: New installation (Janus directory doesn't exist)");
    }
}

/*!
@brief Verifies that the target drive has sufficient free space.
Reads the requirement from the parsed [data] section: neededspaceNet for
network or administrative setup, otherwise neededspace386 / neededspace286
by CPU type. Upgrade mode uses reduced built-in requirements. When [data]
supplies no value, falls back to built-in defaults. Reports insufficient
space through display_message() and returns a failure code so the caller
can release resources and close the log.
@return Non-zero when the target drive has enough free space.
@retval 1 The requirement is met; setup may continue.
@retval 0 Insufficient free space; the caller must abort.
*/
int check_disk_space() {
    long requiredSpace = 0;
    long freeSpace = get_free_disk_space(g_config.windowsDir);

    log_message("Checking setup mode for directory: %s", g_config.windowsDir);

    if (g_config.network_setup || g_config.admin_setup) {
        requiredSpace = g_data.neededspace_net;
        if (requiredSpace == 0) {
            requiredSpace = 200000;
        }
    } else if (g_config.setupMode == 0) {
        switch (g_config.cpu_type) {
            case 2: /* CPU_386 */
                requiredSpace = g_data.neededspace386;
                if (requiredSpace == 0) {
                    requiredSpace = 6300000;
                }
                break;
            case 1: /* CPU_286 */
            case 0: /* CPU_8086 */
            default:
                requiredSpace = g_data.neededspace286;
                if (requiredSpace == 0) {
                    requiredSpace = 4500000;
                }
                break;
        }
    } else {
        switch (g_config.cpu_type) {
            case 2: /* CPU_386 */
                requiredSpace = 3000000;
                break;
            case 1: /* CPU_286 */
                requiredSpace = 2000000;
                break;
            case 0: /* CPU_8086 */
            default:
                requiredSpace = 1500000;
                break;
        }
    }

    log_message("Disk space check - Required: %ld, Available: %ld", requiredSpace, freeSpace);

    if (freeSpace < requiredSpace) {
        char message[100];
        sprintf(message, "Insufficient disk space. Required: %ld, Available: %ld",
                requiredSpace, freeSpace);
        display_message(message);
        log_message("Fatal: %s", message);
        return 0;
    }

    return 1;
}

/*!
 * @brief Resolves the keyboard layout DLL required by the current setup.
 *
 * Walks the chain machine.kbd_type -> [keyboard.types] table reference ->
 * [keyboard.tables] DLL filename. When no machine is selected or its type
 * carries no reference, falls back to the default key from [data].defkeydll.
 * The source disk prefix retained by the table list is stripped from the
 * resulting filename.
 *
 * @param[out] buffer  Receives the DLL filename when one is required.
 * @param[in]  bufsize Capacity of @p buffer in bytes.
 * @return Non-zero when a layout DLL is required, zero otherwise.
 * @retval 1 A DLL filename was copied into @p buffer.
 * @retval 0 No layout DLL is required, or the chain could not be resolved.
 */
static int resolve_keyboard_dll(char *buffer, int bufsize) {
    MachineEntry *machine_entry;
    KbdTypeEntry *type_entry;
    KbdTableEntry *table_entry;
    char near_type[100];
    char near_ref[100];
    char near_dll[100];
    const char *table_ref;
    unsigned int len;

    if (!buffer || bufsize <= 0) {
        return 0;
    }
    buffer[0] = '\0';

    /* Start from the default keyboard table key declared in [data] */
    table_ref = NULL;
    if (g_data.defkeydll && g_data.defkeydll[0] != '\0') {
        len = _fstrlen(g_data.defkeydll);
        if (len >= sizeof(near_ref)) len = sizeof(near_ref) - 1;
        _fstrncpy(near_ref, g_data.defkeydll, len);
        near_ref[len] = '\0';
        table_ref = near_ref;
    }

    /* Prefer the table reference attached to the selected machine type */
    machine_entry = machine_list_get(g_config.selected_machine);
    if (machine_entry && machine_entry->kbd_type) {
        len = _fstrlen(machine_entry->kbd_type);
        if (len >= sizeof(near_type)) len = sizeof(near_type) - 1;
        _fstrncpy(near_type, machine_entry->kbd_type, len);
        near_type[len] = '\0';

        type_entry = kbdtype_list_find(near_type);
        if (type_entry && type_entry->dll) {
            len = _fstrlen(type_entry->dll);
            if (len >= sizeof(near_ref)) len = sizeof(near_ref) - 1;
            _fstrncpy(near_ref, type_entry->dll, len);
            near_ref[len] = '\0';
            table_ref = near_ref;
        }
    }

    if (!table_ref || table_ref[0] == '\0') {
        return 0;
    }

    table_entry = kbdtable_list_find(table_ref);
    if (!table_entry || !table_entry->dll) {
        return 0;
    }

    len = _fstrlen(table_entry->dll);
    if (len >= sizeof(near_dll)) len = sizeof(near_dll) - 1;
    _fstrncpy(near_dll, table_entry->dll, len);
    near_dll[len] = '\0';

    /* The table list stores the filename with its source disk prefix */
    remove_disk_prefix(near_dll);
    if (near_dll[0] == '\0') {
        return 0;
    }

    strncpy(buffer, near_dll, bufsize - 1);
    buffer[bufsize - 1] = '\0';
    return 1;
}

/*!
@brief Creates initial WIN.INI and SYSTEM.INI files for a new installation.
Skipped in upgrade mode. SYSTEM.INI display and mouse driver entries are
taken from the confirmed System Information selections; the font triple
follows the display family (EGA family gets EGA fonts, VGA family gets
VGA fonts) and falls back to the CPU-based default for any other family.
The keyboard layout DLL, when required by the selected machine type or
by [data].defkeydll, is written as an additional keyboard.dll entry.
*/
void setup_configuration() {
    char wininiPath[80];
    char systeminiPath[80];
    char kbd_dll_name[80];
    char display_drv[80];
    char mouse_drv[80];
    const char *disp_key;
    int ega_family;
    int vga_family;
    FILE *winini, *systemini;

    /* Only create configuration files for new installations */
    if (g_config.setupMode == 1) {
        log_message("Skipping configuration file creation for upgrade mode");
        return;
    }
    sprintf(wininiPath,  "%s\\WIN.INI", g_config.windowsDir);
    winini = fopen(wininiPath,  "w");
    if (winini) {
        log_message( "Creating WIN.INI");
        fprintf(winini,  "[Windows]\n");
        fprintf(winini,  "load=\n");
        fprintf(winini,  "run=\n");
        fprintf(winini,  "Beep=yes\n");
        fprintf(winini,  "Spooler=yes\n");
        fprintf(winini,  "NullPort=None\n");
        fprintf(winini,  "BorderWidth=3\n");
        fprintf(winini,  "CursorBlinkRate=530\n");
        fprintf(winini,  "DoubleClickSpeed=452\n");
        fprintf(winini,  "Programs=com exe bat pif\n");
        fprintf(winini,  "Documents=\n");
        fprintf(winini,  "DeviceNotSelectedTimeout=15\n");
        fprintf(winini,  "TransmissionRetryTimeout=45\n");
        fclose(winini);
    } else {
        log_message( "Error: Cannot create WIN.INI");
    }
    sprintf(systeminiPath, "%s\\SYSTEM.INI", g_config.windowsDir);
    systemini = fopen(systeminiPath, "w");
    if (systemini) {
        log_message("Creating SYSTEM.INI");
        fprintf(systemini, "[boot]\n");
        fprintf(systemini, "shell=progman.exe\n");
        /* Read the cached confirmed drivers - the pick-lists may already
         * be released at this point (heap pressure during the copy list
         * build), so sysinfo_get_confirmed_drivers() must not be used. */
        strcpy(display_drv, g_config.display_drv);
        strcpy(mouse_drv, g_config.mouse_drv);
        disp_key = g_config.display_key;
        ega_family = (strncmp(disp_key, "ega", 3) == 0 ||
                      strcmp(disp_key, "sv400a") == 0);
        vga_family = (strncmp(disp_key, "vga", 3) == 0 ||
                      strcmp(disp_key, "ct441") == 0 ||
                      strcmp(disp_key, "v7vga") == 0 ||
                      strcmp(disp_key, "mcga") == 0 ||
                      strcmp(disp_key, "8514") == 0);
        fprintf(systemini, "display.drv=%s\n",
                display_drv[0] != '\0' ? display_drv : "vga.drv");
        fprintf(systemini, "keyboard.drv=keyboard.drv\n");
        fprintf(systemini, "mouse.drv=%s\n",
                mouse_drv[0] != '\0' ? mouse_drv : "mouse.drv");
        if (ega_family) {
            fprintf(systemini, "fixedfon.fon=egafix.fon\n");
            fprintf(systemini, "fonts.fon=egasys.fon\n");
            fprintf(systemini, "oemfonts.fon=egaoem.fon\n");
        } else if (vga_family) {
            fprintf(systemini, "fixedfon.fon=vgafix.fon\n");
            fprintf(systemini, "fonts.fon=vgasys.fon\n");
            fprintf(systemini, "oemfonts.fon=vgaoem.fon\n");
        } else {
            switch (g_config.cpu_type) {
                case 2: /* CPU_386 */
                    fprintf(systemini, "fixedfon.fon=vgafix.fon\n");
                    fprintf(systemini, "fonts.fon=vgasys.fon\n");
                    fprintf(systemini, "oemfonts.fon=vgaoem.fon\n");
                    break;
                case 1: /* CPU_286 */
                    fprintf(systemini, "fixedfon.fon=vgafix.fon\n");
                    fprintf(systemini, "fonts.fon=vgasys.fon\n");
                    fprintf(systemini, "oemfonts.fon=vgaoem.fon\n");
                    break;
                case 0: /* CPU_8086 */
                default:
                    fprintf(systemini, "fixedfon.fon=egafix.fon\n");
                    fprintf(systemini, "fonts.fon=egasys.fon\n");
                    fprintf(systemini, "oemfonts.fon=egaoem.fon\n");
                    break;
            }
        }
        if (resolve_keyboard_dll(kbd_dll_name, sizeof(kbd_dll_name))) {
            fprintf(systemini, "keyboard.dll=%s\n", kbd_dll_name);
            log_message("SYSTEM.INI: keyboard.dll=%s", kbd_dll_name);
        } else {
            log_message("SYSTEM.INI: no keyboard.dll required");
        }
        fclose(systemini);
    } else {
        log_message("Error: Cannot create SYSTEM.INI");
    }
}


/*!
 * @brief Checks whether an INF section contains at least one key=value line.
 *
 * Rewinds the file and scans for the requested section. Used to determine
 * whether a file-copy section has content.
 *
 * @param[in] file Open file handle; it is rewound by this function.
 * @param[in] section_name Section name without brackets.
 * @return Presence of copyable entries.
 * @retval 1 At least one key=value line exists in the section.
 * @retval 0 Section is absent or contains no key=value lines.
 */
int find_file_copy_section(FILE* file, const char* section_name) {
    char line[512];
    char current_section[100] = "";
    int in_target_section = 0;
    char* end;
    
    fseek(file, 0, SEEK_SET);
    
    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = 0;
        
        if (line[0] == '\0' || line[0] == ';') {
            continue;
        }
        
        if (line[0] == '[') {
            end = strchr(line, ']');
            if (end != NULL) {
                *end = '\0';
                strncpy(current_section, line + 1, sizeof(current_section)-1);
                current_section[sizeof(current_section)-1] = '\0';
                in_target_section = (strcmp(current_section, section_name) == 0);
            } else {
                in_target_section = 0;
            }
            continue;
        }
        
        if (in_target_section) {
            if (strchr(line, '=') != NULL) {
                return 1; /* Found files in this section */
            }
        }
    }
    
    return 0;
}

/*!
 * @brief Selects the network configuration.
 *
 * Currently a stub: always selects "nonet" and marks the network as not
 * installed. A full implementation should display a menu built from the
 * [network] section.
 */
void select_network() {
    /* For now, default to nonet */
    /* In full implementation, this would show a network selection dialog */
    strcpy(g_config.selected_network, "nonet");
    g_config.network_installed = 0;
    log_message("Network selected: %s", g_config.selected_network);
}

/*!
 * @brief Splits a mutable comma-separated INF line into key, value, and condition.
 *
 * Replaces commas with null terminators and trims whitespace from all
 * fields. When no comma is present, @p value is set to @p key. The input
 * string is modified in place.
 *
 * @param[in,out] line Line to split; modified in place.
 * @param[out] key Pointer to the key field.
 * @param[out] value Pointer to the value field.
 * @param[out] condition Pointer to the condition field, or NULL when absent.
 */
void parse_line_with_condition(char *line, char **key, char **value, char **condition) {
    char *first_comma = strchr(line, ',');
    char *second_comma = NULL;
    char *val_end;
    char *key_end;
    char *cond_end;
    
    *key = line;
    *value = line;  // default: value = key
    *condition = NULL;
    
    if (first_comma != NULL) {
        *first_comma = '\0';
        *value = first_comma + 1;
        
        second_comma = strchr(*value, ',');
        if (second_comma != NULL) {
            *second_comma = '\0';
            *condition = second_comma + 1;
            
            // Trim condition
            while (**condition && isspace((unsigned char)**condition)) (*condition)++;
            cond_end = *condition + strlen(*condition) - 1;
            while (cond_end > *condition && isspace((unsigned char)*cond_end)) {
                *cond_end = '\0';
                cond_end--;
            }
        }
        
        // Trim value
        while (**value && isspace((unsigned char)**value)) (*value)++;
        val_end = *value + strlen(*value) - 1;
        while (val_end > *value && isspace((unsigned char)*val_end)) {
            *val_end = '\0';
            val_end--;
        }
    }
    
    // Trim key
    while (**key && isspace((unsigned char)**key)) (*key)++;
    key_end = *key + strlen(*key) - 1;
    while (key_end > *key && isspace((unsigned char)*key_end)) {
        *key_end = '\0';
        key_end--;
    }
}

/*!
 * @brief Copies machine-specific system driver files for the selected machine.
 *
 * Uses the selected machine index to obtain the machine entry from the
 * machine list, resolves the system driver file via the [system] section,
 * removes disk prefixes, and copies the file from the source path to the
 * SYSTEM directory.
 *
 * @param[in] config Setup configuration containing selected_machine,
 *                   sourcePath, systemDir, and setupMode.
 */
void copy_machine_files(const SetupConfig* config) {
    MachineEntry* machine_entry;
    char source_path[80], dest_path[80];
    char* filename;
    
    if (config->selected_machine == -1) {
        log_message("No machine selected, skipping machine file copy");
        return;
    }
    
    log_message("Copying machine-specific files for: %s", config->machine_name);
    
    /* Get machine entry directly from machine_list with bounds checking */
    if (config->selected_machine >= machine_list_count()) {
        log_message("Error: Invalid machine index %d, machine list has %d entries", 
                   config->selected_machine, machine_list_count());
        return;
    }
    
    machine_entry = machine_list_get(config->selected_machine);
    if (!machine_entry) {
        log_message("No machine configuration found for index: %d", config->selected_machine);
        return;
    }
    
    /* Copy only the system driver from machine configuration */
    if (machine_entry->system_drv) {
        /* Convert far string to near string for get_string */
        unsigned int len = _fstrlen(machine_entry->system_drv);
        char *near_system_drv = (char*)malloc(len + 1);
        if (near_system_drv) {
            _fstrcpy(near_system_drv, machine_entry->system_drv);
            
            /* Look up filename in system section */
            filename = get_string_default("system", near_system_drv, NULL);
            free(near_system_drv);
        } else {
            filename = NULL;
        }
        
        if (filename) {
            log_message("Found system driver filename for %s: %s", 
                       machine_entry->system_drv, filename);
            remove_disk_prefix(filename);
            log_message("After removing disk prefix: %s", filename);
            
            sprintf(source_path, "%s\\%s", config->sourcePath, filename);
            sprintf(dest_path, "%s\\%s", config->systemDir, filename);
            
            log_message("Copying system driver: %s -> %s", source_path, dest_path);
            if (!copy_file_with_version_check(source_path, dest_path, config->setupMode)) {
                log_message("Warning: Failed to copy system driver: %s", source_path);
            } else {
                log_message("Successfully copied system driver: %s", filename);
            }
            
            free(filename);
        } else {
            log_message("Warning: No system file found for system driver: %s", 
                       machine_entry->system_drv);
        }
    } else {
        log_message("No system driver specified in machine configuration");
    }
    
    /* Note: Other drivers (kbd, mouse, display, etc.) are handled by other parts of setup */
    log_message("Machine-specific file copy completed for: %s", config->machine_name);
}

/*!
 * @brief Caches the confirmed display and mouse configuration in g_config.
 *
 * Copies the display key, driver file, logo code, logo data and mouse
 * driver from the pick-lists into g_config so the lists can be released
 * before the copy list is built. Called once, after the System
 * Information screen is confirmed.
 */
void cache_display_config(void) {
    DisplayEntry *display;
    const char *key;
    unsigned int len;

    g_config.display_key[0] = '\0';
    g_config.display_drv[0] = '\0';
    g_config.display_logo_code[0] = '\0';
    g_config.display_logo_data[0] = '\0';
    g_config.mouse_drv[0] = '\0';

    sysinfo_get_confirmed_drivers(g_config.display_drv, sizeof(g_config.display_drv),
                                  g_config.mouse_drv, sizeof(g_config.mouse_drv));

    key = sysinfo_get_display_key();
    strncpy(g_config.display_key, key, sizeof(g_config.display_key) - 1);
    g_config.display_key[sizeof(g_config.display_key) - 1] = '\0';

    display = display_list_find(key);
    if (display != NULL) {
        if (display->logo_code != NULL) {
            len = _fstrlen(display->logo_code);
            if (len >= sizeof(g_config.display_logo_code)) len = sizeof(g_config.display_logo_code) - 1;
            _fstrncpy(g_config.display_logo_code, display->logo_code, len);
            g_config.display_logo_code[len] = '\0';
        }
        if (display->logo_data != NULL) {
            len = _fstrlen(display->logo_data);
            if (len >= sizeof(g_config.display_logo_data)) len = sizeof(g_config.display_logo_data) - 1;
            _fstrncpy(g_config.display_logo_data, display->logo_data, len);
            g_config.display_logo_data[len] = '\0';
        }
    }

    log_message("cache_display_config: display '%s' drv '%s' logo '%s'+'%s' mouse '%s'",
                g_config.display_key, g_config.display_drv,
                g_config.display_logo_code, g_config.display_logo_data,
                g_config.mouse_drv);
}

/*!
 * @brief Assembles the Windows startup stub WIN.COM, exactly like the
 * original Setup does.
 *
 * WIN.COM is the byte concatenation of three files: the stub WIN.CNF
 * (from [windows.system]), the logo code (.LGO) and the logo data (.RLE)
 * named by the confirmed [display] entry. Logo files carry their source
 * disk prefix ("2:vgalogo.lgo"); the prefix selects the source path from
 * the [disks] registry. When a part is missing the build is skipped with
 * a log message so the caller can fall back to not launching Windows.
 *
 * @return 1 when WIN.COM was written, 0 on any failure.
 * @retval 1 %windir%\WIN.COM now holds CNF + LGO + RLE.
 * @retval 0 A part was missing or the destination could not be written.
 */
int build_win_com(void) {
    char win_com_path[MAX_PATH];
    char cnf_path[MAX_PATH];
    char part_path[MAX_PATH];
    char near_logo[MAX_PATH];
    char *disk_path;
    char disk_char;
    FILE *dst;
    unsigned long total = 0;

    if (g_config.display_logo_code[0] == '\0' || g_config.display_logo_data[0] == '\0') {
        log_message("build_win_com: No logo files for display '%s', skipping WIN.COM build",
                    g_config.display_key);
        return 0;
    }

    /* Part 1: WIN.CNF from the freshly installed SYSTEM directory */
    sprintf(cnf_path, "%s\\WIN.CNF", g_config.systemDir);
    if (!file_exists(cnf_path)) {
        log_message("build_win_com: '%s' not found, skipping WIN.COM build", cnf_path);
        return 0;
    }

    sprintf(win_com_path, "%s\\WIN.COM", g_config.windowsDir);
    dst = fopen(win_com_path, "wb");
    if (!dst) {
        log_message("build_win_com: Cannot create '%s'", win_com_path);
        return 0;
    }

    if (!append_expanded_part(cnf_path, dst, &total)) {
        fclose(dst);
        remove(win_com_path);
        return 0;
    }

    /* logo code (cached with its source disk prefix) */
    strcpy(near_logo, g_config.display_logo_code);
    disk_char = near_logo[0];
    remove_disk_prefix(near_logo);
    disk_path = get_disk_path(disk_char);
    if (disk_path == NULL) {
        log_message("build_win_com: No path for disk '%c', skipping logo code", disk_char);
        fclose(dst);
        remove(win_com_path);
        return 0;
    }
    sprintf(part_path, "%s\\%s", disk_path, near_logo);
    free(disk_path);
    if (!append_expanded_part(part_path, dst, &total)) {
        fclose(dst);
        remove(win_com_path);
        return 0;
    }

    /* logo data */
    strcpy(near_logo, g_config.display_logo_data);
    disk_char = near_logo[0];
    remove_disk_prefix(near_logo);
    disk_path = get_disk_path(disk_char);
    if (disk_path == NULL) {
        log_message("build_win_com: No path for disk '%c', skipping logo data", disk_char);
        fclose(dst);
        remove(win_com_path);
        return 0;
    }
    sprintf(part_path, "%s\\%s", disk_path, near_logo);
    free(disk_path);
    if (!append_expanded_part(part_path, dst, &total)) {
        fclose(dst);
        remove(win_com_path);
        return 0;
    }

    fclose(dst);
    log_message("build_win_com: WIN.COM built at '%s' (%lu bytes)", win_com_path, total);
    return 1;
}

/*!
 * @brief Displays the machine-type selection menu and records the choice.
 *
 * Parses the [machine] section, builds menu items from valid lines,
 * displays the menu, and stores the selected index and machine name in
 * @p config. Falls back to the default MS-DOS or PC-DOS machine when
 * the section is missing or no valid entries are found.
 *
 * @param[in,out] config Setup configuration to update.
 */
void select_machine_type(SetupConfig* config) {
    LPINF_SECTION hSection;
    int line_count;
    int i;
    int j;
    char** menu_items;
    int item_count;
    int choice;
    char line_copy[256];
    LPCSTR far_line;
    char *k;
    char *p;
    char *tail;
    int menu_index;
    MachineEntry* machine_entry;
    unsigned int len;

    log_message("Selecting machine type");

    hSection = InfFindSection(g_hInf, (LPCSTR)"machine");
    if (!hSection) {
        log_message("No machine section found, using default");
        config->selected_machine = 0;
        strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        return;
    }
    line_count = InfGetLineCount(hSection);
    if (line_count == 0) {
        log_message("No machine section found, using default");
        config->selected_machine = 0;
        strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        return;
    }

    /* Count valid machine entries (lines with a non-empty key) */
    item_count = 0;
    for (i = 0; i < line_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) {
            continue;
        }
        _fstrncpy(line_copy, far_line, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';
        k = line_copy;
        while (*k && isspace((unsigned char)*k)) k++;
        if (*k == '\0' || *k == ';') {
            continue;
        }
        p = strchr(line_copy, '=');
        if (!p) {
            p = strchr(line_copy, ',');
        }
        if (p) {
            *p = '\0';
        }
        k = line_copy;
        while (*k && isspace((unsigned char)*k)) k++;
        if (*k) {
            item_count++;
        }
    }

    if (item_count == 0) {
        log_message("No machine entries found, using default");
        config->selected_machine = 0;
        strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        return;
    }

    /* Create menu items */
    menu_items = (char**)malloc(item_count * sizeof(char*));
    if (!menu_items) {
        log_message("Memory allocation failed for machine menu");
        config->selected_machine = 0;
        strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        return;
    }
    for (i = 0; i < item_count; i++) {
        menu_items[i] = NULL;
    }

    /* Second pass: extract keys into menu items */
    menu_index = 0;
    for (i = 0; i < line_count && menu_index < item_count; i++) {
        far_line = InfGetLine(hSection, i);
        if (!far_line) {
            continue;
        }
        _fstrncpy(line_copy, far_line, sizeof(line_copy) - 1);
        line_copy[sizeof(line_copy) - 1] = '\0';
        k = line_copy;
        while (*k && isspace((unsigned char)*k)) k++;
        if (*k == '\0' || *k == ';') {
            continue;
        }
        p = strchr(line_copy, '=');
        if (!p) {
            p = strchr(line_copy, ',');
        }
        if (p) {
            *p = '\0';
        }
        k = line_copy;
        while (*k && isspace((unsigned char)*k)) k++;
        if (*k) {
            tail = k + strlen(k) - 1;
            while (tail > k && isspace((unsigned char)*tail)) {
                *tail = '\0';
                tail--;
            }
            menu_items[menu_index] = (char*)malloc(strlen(k) + 1);
            if (!menu_items[menu_index]) {
                log_message("Memory allocation failed for machine menu item");
                for (j = 0; j < menu_index; j++) {
                    free(menu_items[j]);
                }
                free(menu_items);
                config->selected_machine = 0;
                strcpy(config->machine_name, "MS-DOS or PC-DOS System");
                return;
            }
            strcpy(menu_items[menu_index], k);
            menu_index++;
        }
    }

    /* Display machine selection menu */
    display_header("Select Machine Type");
    choice = display_menu(10, 5, 60, item_count, "Select your computer type:", menu_items, item_count);

    /* Free menu items */
    for (i = 0; i < item_count; i++) {
        if (menu_items[i]) {
            free(menu_items[i]);
        }
    }
    free(menu_items);

    if (choice >= 0 && choice < item_count) {
        config->selected_machine = choice;
        machine_entry = machine_list_get(choice);
        if (machine_entry && machine_entry->description) {
            len = _fstrlen(machine_entry->description);
            if (len < sizeof(config->machine_name)) {
                _fstrcpy(config->machine_name, machine_entry->description);
            }
        } else {
            strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        }
        log_message("Selected machine: %s", config->machine_name);
    } else {
        config->selected_machine = 0;
        strcpy(config->machine_name, "MS-DOS or PC-DOS System");
        log_message("Using default machine: %s", config->machine_name);
    }
}

/*!
@brief Executes the file-copy phase using the file-list system.
Counts every entry first to obtain the progress denominator, paints the
copy screen with "File Copy" as the current stage, then iterates through
unique disk characters in the file list. The user is prompted to insert
each disk or to type an alternate source path; the copy screen is
repainted afterwards because the prompt repaints the whole screen. An
entered alternate path replaces the disk registry path for that disk.
Files from disk -1 (full-path sources like SETUP.EXE) are copied without
prompting. A failed copy opens the file-error dialog: Retry repeats the
attempt, Cancel aborts the phase.
@return Non-zero when all files were copied successfully.
@retval 1 All files copied successfully or intentionally skipped.
@retval 0 User cancelled the operation, or a disk path was missing.
*/
int copy_files() {
    char disks[10];
    char alt_path[MAX_PATH];
    int disk_count;
    int i;
    FileCopyEntry *current;
    char source_path[MAX_PATH];
    char dest_path[MAX_PATH];
    char copy_desc[MAX_PATH + 16];
    char *disk_path;
    int result;
    int total_copied = 0;
    int total_failed = 0;
    int total_files = 0;
    int current_disk = -1;

    log_message("copy_files: Starting file copy using file list system");

    /* Get unique disks */
    disk_count = file_list_get_unique_disks(disks, sizeof(disks));
    if (disk_count == 0) {
        log_message("copy_files: No files to copy");
        return 1;
    }

    log_message("copy_files: Found %d unique disks", disk_count);

    /* Count all entries first so the progress bar has a denominator */
    for (i = 0; i < disk_count; i++) {
        current = file_list_first_by_disk(disks[i]);
        while (current) {
            total_files++;
            current = file_list_next_by_disk(disks[i], current);
        }
    }

    log_message("copy_files: %d files to copy", total_files);

    clear_screen();
    draw_stage_panel(4);
    put_string_at(24, 5, "Setup is copying files to your hard disk.",
                  (MAIN_BG << 4) | MAIN_FG);
    display_progress(0, total_files, "");

    /* Process each disk */
    for (i = 0; i < disk_count; i++) {
        int disk_char = disks[i];

        log_message("copy_files: Processing disk '%c' (value=%d)",
                    (disk_char >= 32 && disk_char <= 126) ? disk_char : '?',
                    disk_char);

        /* Check if this is a full-path source (disk == -1, stored as 255) */
        if ((unsigned char)disk_char == 255) {
            /* Full path source - no disk prompt needed, no path construction */
            disk_path = NULL;
        } else {
            /* Prompt only when switching to a different physical disk */
            if (disk_char != current_disk) {
                if (!prompt_for_disk_path((char)disk_char, alt_path, sizeof(alt_path))) {
                    log_message("copy_files: User cancelled for disk '%c'", disk_char);
                    return 0;
                }
                current_disk = disk_char;
                clear_screen();
                draw_stage_panel(4);
                put_string_at(24, 5, "Setup is copying files to your hard disk.",
                              (MAIN_BG << 4) | MAIN_FG);
            }

            /* Alternate path typed by the user wins over the disk registry */
            if (alt_path[0] != '\0') {
                disk_path = (char *)malloc(strlen(alt_path) + 1);
                if (!disk_path) {
                    log_message("copy_files: ERROR - out of memory for alternate path");
                    return 0;
                }
                strcpy(disk_path, alt_path);
                log_message("copy_files: Using alternate path '%s' for disk '%c'",
                            disk_path, disk_char);
            } else {
                /* Get disk path from disk_list */
                disk_path = get_disk_path(disk_char);
                if (!disk_path || disk_path[0] == '\0') {
                    log_message("copy_files: ERROR - No path for disk '%c'", disk_char);
                    if (disk_path) free(disk_path);
                    return 0;
                }
            }
        }

        /* Copy each file of this disk (zero-allocation iteration) */
        current = file_list_first_by_disk((char)disk_char);
        if (!current) {
            log_message("copy_files: No entries for disk '%c'", disk_char);
            if (disk_path) free(disk_path);
            continue;
        }

        while (current) {
            /* Build source path */
            if ((unsigned char)disk_char == 255) {
                /* Full path - use source_name as-is */
                strncpy(source_path, current->source_name, sizeof(source_path) - 1);
                source_path[sizeof(source_path) - 1] = '\0';
            } else {
                sprintf(source_path, "%s\\%s", disk_path, current->source_name);
            }

            /* Build destination path */
            sprintf(dest_path, "%s\\%s", current->dest_dir, current->dest_name);

            log_message("copy_files: Copying '%s' -> '%s'", source_path, dest_path);
            sprintf(copy_desc, "Copying: %s", current->source_name);
            display_progress(total_copied, total_files, copy_desc);

            /* Copy file with version check */
            result = copy_file_with_version_check(source_path, dest_path, g_config.setupMode);
            while (!result) {
                log_message("copy_files: WARNING - Failed to copy '%s'", source_path);
                total_failed++;
                if (!display_file_error(current->source_name)) {
                    log_message("copy_files: User cancelled on '%s'", source_path);
                    if (disk_path) free(disk_path);
                    return 0;
                }
                result = copy_file_with_version_check(source_path, dest_path, g_config.setupMode);
            }

            total_copied++;
            display_progress(total_copied, total_files, copy_desc);
            current = file_list_next_by_disk((char)disk_char, current);
        }

        if (disk_path) free(disk_path);
    }

    display_progress(total_copied, total_files, "");
    log_message("copy_files: Completed - copied %d files, failed %d", total_copied, total_failed);

    return 1;
}

