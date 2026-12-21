/*!
 * @file setup.c
 * @brief Main entry point and orchestration for the Janus 3.0 Setup Stage 1 (DOS Mode Setup).
 *
 * This module initializes the setup configuration, parses command-line arguments,
 * coordinates hardware detection, drives the user interface flow, and triggers
 * the file copying and system configuration processes.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <process.h>
#include "setup_core.h"
#include "resources.h"
#include "system_info.h"
#include "file_utils.h"
#include "log.h"
#include "ui.h"
#include "dialog.h"
#include "screens.h"
#include "inf_parser.h"
#include "inf_data.h"
#include "language_list.h"
#include "network_list.h"
#include "kbdtable_list.h"
#include "display_list.h"
#include "mouse_list.h"

/*!
 * @brief Launches Stage 2 of the setup process (Janus environment).
 *
 * Constructs the path to WIN.COM in the target Janus directory and
 * replaces the Setup process image with it via execl(). On success the
 * function does not return: Setup is unloaded and WIN.COM runs in its
 * place, freeing conventional memory. The log is closed before the
 * transfer so the file handle is not inherited by WIN.COM.
 *
 * @return 0 if WIN.COM was not found; 1 if the process transfer failed.
 * @retval 0 WIN.COM was not found; setup completed without launching Janus.
 * @retval 1 execl() failed; WIN.COM exists but could not be started.
 */
int launch_stage2() 
{
    char win_com_path[MAX_PATH];
    char near_startup[MAX_PATH];
    unsigned int len;

    /* Take the startup program name from [data], fall back to WIN.COM */
    if (g_data.startup && g_data.startup[0] != '\0') {
        len = _fstrlen(g_data.startup);
        if (len >= sizeof(near_startup)) len = sizeof(near_startup) - 1;
        _fstrncpy(near_startup, g_data.startup, len);
        near_startup[len] = '\0';
    } else {
        strcpy(near_startup, "WIN.COM");
    }

    /* Only try to launch Janus, not setup again */
    sprintf(win_com_path, "%s\\%s", g_config.windowsDir, near_startup);

    if (file_exists(win_com_path)) {
        log_message("Launching " PRODUCT_NAME ": %s", win_com_path);
        printf("\nSetup completed successfully. Launching " PRODUCT_NAME "...\n");
        /* Close the log so the handle is not inherited by WIN.COM */
        log_close();
        /* Replace Setup with WIN.COM; execl returns only on failure */
        execl(win_com_path, win_com_path, NULL);
        printf("Error: failed to launch " PRODUCT_NAME ".\n");
        return 1;
    }

    /* If WIN.COM not found, just exit successfully */
    log_message(PRODUCT_NAME " Setup completed. WIN.COM not found, exiting.");
    printf("\n" PRODUCT_NAME " Setup completed successfully.\n");
    printf("You can now run " PRODUCT_NAME " by typing WIN at the command prompt.\n");
    return 0;
}

/*!
 * @brief Prints the command-line usage and available switches.
 *
 * Writes the list of supported Setup switches to standard output and
 * returns to the caller. The function does not terminate the program
 * and does not modify the global configuration; exiting after /? is
 * performed by parse_command_line().
 *
 * @sa parse_command_line
 */
void display_command_line_help(void)
{
    printf(PRODUCT_NAME " Setup Command Line Switches:\n\n");
    printf("/?      Display this help message\n");
    printf("/i      Ignore automatic hardware detection\n");
    printf("/n      Set up a shared copy of " PRODUCT_NAME " from a network server\n");
    printf("/a      Administrative Setup: copy all files to network server and mark as read-only\n");
    printf("/b      Set up " PRODUCT_NAME " with monochrome display attributes\n");
    printf("/t      Search for incompatible software (for maintenance only)\n");
    printf("/h:filename Run Batch Mode Setup using the specified system settings file\n");
    printf("/o:filename Specify the SETUP.INF file\n");
    printf("/s:filename Specify the path for " PRODUCT_NAME " installation disks\n\n");
}

/*!
 * @brief Parses command-line arguments and updates the setup configuration.
 *
 * Iterates through the provided argv array, identifying switches and
 * their corresponding values. Updates the SetupConfig structure with
 * flags (e.g., network setup, admin setup) and paths (e.g., source path,
 * custom INF file).
 *
 * @param[in] argc Argument count.
 * @param[in] argv Array of argument strings.
 */
void parse_command_line(int argc, char *argv[])
{
    int i;
    
    for (i = 1; i < argc; i++) {
        if (argv[i][0] == '/' || argv[i][0] == '-') {
            if (strlen(argv[i]) < 2) {
                log_message("Warning: Invalid command line switch: %s", argv[i]);
                continue;
            }
            
            switch (tolower(argv[i][1])) {
                case '?':
                    display_command_line_help();
                    exit(0);
                    break;
                    
                case 'i':
                    g_config.ignore_autodetect = 1;
                    log_message("Command line: /i - Ignore automatic hardware detection");
                    break;
                    
                case 'n':
                    g_config.network_setup = 1;
                    log_message("Command line: /n - Network setup");
                    break;
                    
                case 'a':
                    g_config.admin_setup = 1;
                    log_message("Command line: /a - Administrative setup");
                    break;
                    
                case 'b':
                    g_config.monochrome_setup = 1;
                    log_message("Command line: /b - Monochrome display");
                    break;
                    
                case 't':
                    g_config.scan_incompatible = 1;
                    log_message("Command line: /t - Scan for incompatible software");
                    break;
                    
                case 'h':
                    if (strlen(argv[i]) > 3 && argv[i][2] == ':') 
                    {
                        strncpy(g_config.batch_file, argv[i] + 3, sizeof(g_config.batch_file) - 1);
                        g_config.batch_file[sizeof(g_config.batch_file) - 1] = '\0';
                        log_message("Command line: /h:%s - Batch mode setup", g_config.batch_file);
                    } else {
                        log_message("Warning: Invalid /h switch format: %s", argv[i]);
                    }
                    break;
                    
                case 'o':
                    if (strlen(argv[i]) > 3 && argv[i][2] == ':') 
                    {
                        strncpy(g_config.inf_filename, argv[i] + 3, sizeof(g_config.inf_filename) - 1);
                        g_config.inf_filename[sizeof(g_config.inf_filename) - 1] = '\0';
                        log_message("Command line: /o:%s - Custom INF file", g_config.inf_filename);
                    } else {
                        log_message("Warning: Invalid /o switch format: %s", argv[i]);
                    }
                    break;
                    
                case 's':
                    if (strlen(argv[i]) > 3 && argv[i][2] == ':') {
                        strncpy(g_config.sourcePath, argv[i] + 3, sizeof(g_config.sourcePath) - 1);
                        g_config.sourcePath[sizeof(g_config.sourcePath) - 1] = '\0';
                        log_message("Command line: /s:%s - Custom source path", g_config.sourcePath);
                    } else {
                        log_message("Warning: Invalid /s switch format: %s", argv[i]);
                    }
                    break;
                    
                default:
                    log_message("Warning: Unknown command line switch: %s", argv[i]);
                    break;
            }
        } else {
            /* If arg without switch, consider it is a path to source files */
            if (g_config.sourcePath[0] == '\0') 
            {
                strncpy(g_config.sourcePath, argv[i], sizeof(g_config.sourcePath) - 1);
                g_config.sourcePath[sizeof(g_config.sourcePath) - 1] = '\0';
                log_message("Command line: source path = %s", g_config.sourcePath);
            }
        }
    }
}

/*!
 * @brief Main entry point for the Setup executable.
 *
 * Orchestrates the entire Stage 1 setup sequence:
 * -# Initializes default configuration and logging.
 * -# Parses command-line arguments.
 * -# Opens the INF file and pre-parses its [data] section.
 * -# Displays the welcome screen.
 * -# Parses [machine], then detects CPU and machine type.
 * -# Parses the component lists shown on the System Information screen.
 * -# Prompts for setup type and installation directory.
 * -# Detects the setup mode and checks disk space.
 * -# Confirms the configuration and creates the target directories.
 * -# Parses the file-copy sections and executes the copy process.
 * -# Assembles WIN.COM, updates AUTOEXEC.BAT, CONFIG.SYS and the INI files.
 * -# Launches Stage 2 (Janus Setup).
 *
 * @param[in] argc Argument count.
 * @param[in] argv Array of argument strings.
 * @return 0 on success, 1 on critical failure.
 * @retval 0 Setup completed successfully (files copied, configuration updated, Stage 2 launched).
 * @retval 1 A critical error occurred: file copy failed or WIN.COM could not be started.
 */
int main(int argc, char *argv[])
{
    int setup_type = 0;
    int exit_code = 0;

    /* Initialize configuration */
    setup_config_init();

    /* Initialize logging */
    log_init();

    /* Parse command line */
    parse_command_line(argc, argv);

    /* Initialize UI */
    init_ui();
    setup_loading_screen();

    /* Load INF file */
    if (g_config.inf_filename[0] == '\0')
    {
        strcpy(g_config.inf_filename, "SETUP.INF");
    }
    g_hInf = InfOpen(g_config.inf_filename);

    /* The original Setup checks the INF immediately and aborts here,
       before any welcome screen, when SETUP.INF cannot be opened */
    if (g_hInf == NULL || !file_exists(g_config.inf_filename)) {
        log_message("Fatal: cannot open INF file %s", g_config.inf_filename);
        display_error_dialog("Setup is having trouble opening SETUP.INF.",
                             "Please check your Windows disk to see if",
                             "this file is available.");
        log_close();
        return 1;
    }

    /* Pre-parse SETUP.INF according config */
    preparse_inf_file();

    /* Display welcome screen */
    setup_welcome();

    /* Parse [machine] so detection can map the detected ID to a list index */
    parse_machine_section();

    /* Detect hardware */
    if (!g_config.ignore_autodetect)
    {
        const char *machine_id;

        g_config.cpu_type = detect_cpu_type();
        log_message("Detected CPU type: %d", g_config.cpu_type);

        /* Auto-detect machine type */
        machine_id = detect_machine_id();
        g_config.selected_machine = machine_list_find_by_id(machine_id);
        if (g_config.selected_machine < 0) {
            /* Fallback to generic MS-DOS System (ID "1") */
            g_config.selected_machine = machine_list_find_by_id("1");
        }
        log_message("Detected machine ID: %s, index: %d",
                    machine_id, g_config.selected_machine);
    }

    /* Parse the component lists reviewed on the System Information screen */
    parse_display_section();
    parse_mouse_section();
    parse_kbdtype_section();
    parse_kbdlay_section();
    parse_language_section();
    parse_network_section();

    /* Display setup type menu */
    setup_type = setup_type_menu();

    /* Get installation directory */
    setup_directory_menu(g_config.windowsDir);

    /* Update system directories based on Janus directory */
    sprintf(g_config.systemDir, "%s\\SYSTEM", g_config.windowsDir);
    sprintf(g_config.tempDir, "%s\\TEMP", g_config.windowsDir);

    /* Select network if needed */
    if (g_config.network_setup)
    {
        select_network();
    }

    /* Detect setup mode */
    detect_setup_mode();

    /* Check disk space */
    check_disk_space();

    /* Display configuration confirmation */
    display_configuration_confirmation(g_config.windowsDir,
                                       setup_type == 0 ? "Express" :
                                       setup_type == 1 ? "Custom" : "Minimum");

    /* Setup directories */
    setup_directories();

    /* Parse [disks] so the copy phase can resolve source paths and labels */
    parse_disks_section();

    /* The System Information screen is done. Cache what the later phases
       need from the display and mouse lists, then release ALL pick-lists:
       the copy list of all five disks needs the heap more than they do,
       and the copy phase itself allocates nothing (zero-allocation
       iteration), so the freed space carries the copy through. */
    cache_display_config();
    display_list_free();
    mouse_list_free();
    language_list_free();
    network_list_free();
    kbdtable_list_free();

    /* parse SETUP.INF according config */
    parse_inf_file();

    /* Copy files */
    if (!copy_files())
    {
        log_message("File copy failed");
        display_error_dialog("File copy failed.", "Please check the log file", "for details.");
        exit_code = 1;
        goto cleanup;
    }

    /* Assemble WIN.COM (WIN.CNF + logo code + logo data) like the original */
    build_win_com();

    /* Update configuration */
    update_autoexec_bat();
    update_config_sys();
    setup_configuration();

    /* Display completion screen */
    display_completion_screen();

    /* Launch stage 2 */
    exit_code = launch_stage2();

cleanup:
    /* Cleanup */
    free_resources();
    log_close();
    return exit_code;
}
