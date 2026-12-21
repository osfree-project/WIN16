#ifndef SETUP_CORE_H
#define SETUP_CORE_H

#include "file_utils.h"
#include "setupinf.h"

#define VENDOR_NAME "osFree"
#define PRODUCT_NAME "Janus"
#define PRODUCT_VERSION "3.0"

/* Configuration structure to encapsulate global state */
typedef struct {
    char windowsDir[MAX_PATH];
    char systemDir[MAX_PATH];
    char tempDir[MAX_PATH];
    char sourcePath[MAX_PATH];
    char logFile[MAX_PATH];
    int cpu_type;
    int setupMode;
    char inf_filename[MAX_PATH];
    char selected_network[50];
    int network_installed;
    
    /* Command line flags */
    int ignore_autodetect;
    int network_setup;
    int admin_setup;
    int monochrome_setup;
    int scan_incompatible;
    char batch_file[MAX_PATH];
    
    /* Machine selection */
    int selected_machine;
    char machine_name[50];

    /* Confirmed display configuration, cached before the pick-lists are
     * released: used by SYSTEM.INI generation and the WIN.COM build. */
    char display_key[64];      /*!< [display] key, e.g. "vga" */
    char display_drv[64];      /*!< display driver file, e.g. "vga.drv" */
    char display_logo_code[64];/*!< logo code file with disk prefix */
    char display_logo_data[64];/*!< logo data file with disk prefix */
    char mouse_drv[64];        /*!< mouse driver file, e.g. "mouse.drv" */
} SetupConfig;

extern SetupConfig g_config;

extern HINF g_hInf;

/* Initialize configuration with default values */
void setup_config_init();

/* File operations with setup context */
int copy_file_with_version_check(const char *source, const char *dest, int setupMode);

/* System configuration */
void update_autoexec_bat();
void update_config_sys(void);
void setup_directories();
void detect_setup_mode();
int check_disk_space(void);
void setup_configuration();

/* File copying logic */
int find_file_copy_section(FILE* file, const char* section_name);
void remove_disk_prefix(char *str);
void parse_line_with_condition(char *line, char **key, char **value, char **condition);
int copy_files();

/* Machine selection and configuration */
void select_machine_type(SetupConfig* config);
void copy_machine_files(const SetupConfig* config);

/*!
 * @brief Assembles the Windows startup stub WIN.COM from WIN.CNF plus
 * the logo code and logo data of the confirmed display driver.
 *
 * Mirrors the original Setup: WIN.COM is the byte concatenation of the
 * three parts. Logo files are resolved through their [disks] prefix.
 *
 * @return 1 when WIN.COM was written to %windir%, 0 on any failure.
 * @retval 1 %windir%\WIN.COM holds CNF + LGO + RLE.
 * @retval 0 A part was missing or the destination could not be written.
 */
int build_win_com(void);

/*!
 * @brief Caches the confirmed display and mouse configuration into
 * g_config so the pick-lists can be released before the copy phase.
 *
 * Must be called after the System Information screen is confirmed and
 * before display_list_free()/mouse_list_free().
 */
void cache_display_config(void);

/*!
 * @brief Prompts the user to select a network configuration.
 *
 * Currently acts as a stub, defaulting to "nonet" and marking
 * the network as not installed. In a full implementation, this
 * would display a menu populated from the [network] section of SETUP.INF.
 */
void select_network();

#endif
