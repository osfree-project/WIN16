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
void check_disk_space();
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
 * @brief Prompts the user to select a network configuration.
 *
 * Currently acts as a stub, defaulting to "nonet" and marking
 * the network as not installed. In a full implementation, this
 * would display a menu populated from the [network] section of SETUP.INF.
 *
 * @param[in,out] config Pointer to the SetupConfig structure to update.
 *                       Sets the @c selected_network and @c network_installed fields.
 */
void select_network();

#endif
