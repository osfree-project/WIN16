/*!
 * @file screens.c
 * @brief Full-screen UI panels for the Setup flow.
 *
 * Implements the loading, welcome, setup-type, directory-selection,
 * configuration-confirmation, and completion screens. Each screen
 * draws its content, waits for user input, and handles F1 (help)
 * and F3 (exit) keys.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <conio.h>
#include <dos.h>
#include "setup_core.h"
#include "screens.h"
#include "ui.h"
#include "resources.h"
#include "help.h"
#include "dialog.h"

/*!
 * @brief Displays the "Reading SETUP.INF..." loading screen.
 *
 * Clears the screen, draws the standard header, and shows a single
 * status message in the footer. No user interaction is required.
 */
void setup_loading_screen(void) {
    int i;
    clear_screen_direct();
    draw_standard_header();
    
    /* Только сообщение в футере */
    for (i = 0; i < SCREEN_WIDTH; i++) {
        put_char_at(i, SCREEN_HEIGHT - 1, ' ', (HEADER_BG << 4) | HEADER_FG);
    }
    put_string_at(2, SCREEN_HEIGHT - 1, "Reading SETUP.INF...", (HEADER_BG << 4) | HEADER_FG);
}

/*!
 * @brief Displays the Setup welcome screen and waits for the user.
 *
 * Shows the introductory text and waits for ENTER to proceed,
 * F1 for help, F3/ESC for exit confirmation. Loops until the user
 * chooses to continue.
 */
void setup_welcome(void) {
    int key;
    int done = 0;
    
    clear_screen();
    draw_main_content_area();
    draw_standard_header();
    
    put_string_at(6, 4, "Welcome to Setup.", (MAIN_BG << 4) | WHITE);
    put_string_at(6, 6, "The Setup program for " VENDOR_NAME " " PRODUCT_NAME " " PRODUCT_VERSION " prepares " PRODUCT_NAME, (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 7, "to run on your computer. Each Setup screen has basic instructions for", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 8, "completing a step of the installation. If you want additional", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 9, "information and instructions about a screen or option, please press", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 10, "the Help key, F1.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 12, "To learn how to use " PRODUCT_NAME " Setup, press F1.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 14, "To install " PRODUCT_NAME " on your computer now, press ENTER.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(6, 16, "To exit Setup without installing " PRODUCT_NAME ", press F3.", (MAIN_BG << 4) | MAIN_FG);

    while (!done) {
        if (kbhit()) {
            key = getch();
            if (key == 13) {
                done = 1;
            } else if (key == 0) {
                key = getch();
                if (key == 0x3B) {
                    display_help_screens("welcome");
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                }
            } else if (key == 27) {
                if (display_exit_confirmation()) {
                    exit(0);
                }
            }
        }
        delay(50);
    }
}

/*!
 * @brief Displays the setup type selection menu (Express/Custom/Minimum).
 *
 * @return Setup type identifier: 0 for Express, 1 for Custom, 2 for Minimum.
 * @retval 1 The only value returned by the current stub (Custom setup).
 *
 * @note Currently a stub that always returns 1 (Custom).
 */
int setup_type_menu(void) {
    return 1;
}

/*!
 * @brief Displays the directory-selection screen with an editable input box.
 *
 * Shows the recommended installation directory and allows the user to
 * modify it character by character. ENTER confirms the entry.
 *
 * @param[out] directory Buffer to receive the confirmed directory path.
 *                       Must be at least 80 bytes.
 */
void setup_directory_menu(char *directory) {
    char input[80];
    char* default_dir = "C:\\WINDOWS";
    int pos;
    int key;
    int done = 0;
    int i;
    
    strcpy(input, default_dir);
    
    clear_screen();
    draw_main_content_area();
    draw_standard_header();
    
    put_string_at(8, 5, "Setup is ready to install " PRODUCT_NAME " into the following", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 6, "directory, which it will create on your hard disk:", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 8, PRODUCT_NAME " directory:", (MAIN_BG << 4) | MAIN_FG);
    
    for (i = 0; i < 40; i++) {
        put_char_at(25 + i, 9, ' ', (INPUT_BG << 4) | INPUT_FG);
    }
    
    put_string_at(25, 9, input, (INPUT_BG << 4) | INPUT_FG);
    
    put_string_at(8, 12, "If you want to install " PRODUCT_NAME " in a different directory", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 13, "and/or drive, use the BACKSPACE key to erase the name", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 14, "shown above. Then type the name of the directory where", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 15, "you want to store your " PRODUCT_NAME " files.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 17, "When the directory shown above is correctly named,", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 18, "press ENTER to continue Setup.", (MAIN_BG << 4) | MAIN_FG);
    
    pos = strlen(input);
    set_cursor_pos(25 + pos, 9);
    show_cursor();
    
    while (!done) {
        if (kbhit()) {
            key = getch();
            
            if (key == 13) {
                strcpy(directory, input);
                done = 1;
            } else if (key == 27) {
                if (display_exit_confirmation()) {
                    exit(0);
                }
            } else if (key == 8) {
                if (pos > 0) {
                    pos--;
                    input[pos] = '\0';
                    put_char_at(25 + pos, 9, ' ', (INPUT_BG << 4) | INPUT_FG);
                    set_cursor_pos(25 + pos, 9);
                }
            } else if (key >= 32 && key <= 126) {
                if (pos < 79) {
                    input[pos] = key;
                    pos++;
                    input[pos] = '\0';
                    put_char_at(25 + pos - 1, 9, key, (INPUT_BG << 4) | INPUT_FG);
                    set_cursor_pos(25 + pos, 9);
                }
            } else if (key == 0) {
                key = getch();
                if (key == 0x3B) {
                    display_help_screens("directory");
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                }
            }
        }
        delay(50);
    }
    
    hide_cursor();
}

/*!
 * @brief Displays the configuration summary and waits for confirmation.
 *
 * Shows the installation directory and setup type, then waits for
 * ENTER to continue. F1 shows help, F3/ESC opens exit confirmation.
 * Redraws the screen after returning from help or yes/no dialogs.
 *
 * @param[in] windows_dir Confirmed installation directory path.
 * @param[in] setup_type  Setup type label ("Express", "Custom", "Minimum").
 */
void display_configuration_confirmation(const char* windows_dir, const char* setup_type) {
    int key;
    int done = 0;
    
    clear_screen();
    draw_main_content_area();
    draw_standard_header();
    
    put_string_at(8, 5, "Setup is ready to install " PRODUCT_NAME " " PRODUCT_VERSION ".", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 7, "The following settings will be used:", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 9, "Installation Directory:", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 10, windows_dir, (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 12, "Setup Type: ", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(20, 12, setup_type, (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 14, "Press ENTER to continue Setup.", (MAIN_BG << 4) | MAIN_FG);
    
    while (!done) {
        if (kbhit()) {
            key = getch();
            if (key == 13) {
                done = 1;
            } else if (key == 0) {
                key = getch();
                if (key == 0x3B) {  /* F1 - Help */
                    display_help_screens("configuration");
                    /* После возврата из help перерисовываем экран */
                    clear_screen();
                    draw_main_content_area();
                    
                    put_string_at(8, 5, "Setup is ready to install " PRODUCT_NAME " " PRODUCT_VERSION ".", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 7, "The following settings will be used:", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 9, "Installation Directory:", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 10, windows_dir, (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 12, "Setup Type: ", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(20, 12, setup_type, (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 14, "Press ENTER to continue Setup.", (MAIN_BG << 4) | MAIN_FG);
                } else if (key == 0x3D) {  /* F3 - Exit */
                    if (display_yesno("Are you sure you want to exit Setup?")) {
                        exit(0);
                    }
                    /* После возврата из yesno перерисовываем экран */
                    clear_screen();
                    draw_main_content_area();
                    
                    put_string_at(8, 5, "Setup is ready to install " PRODUCT_NAME " " PRODUCT_VERSION ".", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 7, "The following settings will be used:", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 9, "Installation Directory:", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 10, windows_dir, (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 12, "Setup Type: ", (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(20, 12, setup_type, (MAIN_BG << 4) | MAIN_FG);
                    put_string_at(8, 14, "Press ENTER to continue Setup.", (MAIN_BG << 4) | MAIN_FG);
                }
            } else if (key == 27) {
                if (display_yesno("Are you sure you want to exit Setup?")) {
                    exit(0);
                }
                /* После возврата из yesno перерисовываем экран */
                clear_screen();
                draw_main_content_area();
                
                put_string_at(8, 5, "Setup is ready to install " PRODUCT_NAME " " PRODUCT_VERSION ".", (MAIN_BG << 4) | MAIN_FG);
                put_string_at(8, 7, "The following settings will be used:", (MAIN_BG << 4) | MAIN_FG);
                put_string_at(8, 9, "Installation Directory:", (MAIN_BG << 4) | MAIN_FG);
                put_string_at(8, 10, windows_dir, (MAIN_BG << 4) | MAIN_FG);
                put_string_at(8, 12, "Setup Type: ", (MAIN_BG << 4) | MAIN_FG);
                put_string_at(20, 12, setup_type, (MAIN_BG << 4) | MAIN_FG);
                put_string_at(8, 14, "Press ENTER to continue Setup.", (MAIN_BG << 4) | MAIN_FG);
            }
        }
        delay(50);
    }
}

/*!
 * @brief Displays the "Setup is complete" screen and waits for ENTER.
 *
 * Instructs the user to remove disks and press ENTER to start
 * Janus. F1 shows help, F3/ESC opens exit confirmation.
 */
void display_completion_screen(void) {
    int i;
    clear_screen();
    draw_main_content_area();
    draw_standard_header();
    
    put_string_at(8, 10, "Setup is complete.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 12, "Please remove any disks from your drives and", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(8, 13, "press ENTER to start " PRODUCT_NAME " and continue Setup.", (MAIN_BG << 4) | MAIN_FG);
    
    /* Специальный футер для экрана завершения */
    for (i = 0; i < SCREEN_WIDTH; i++) {
        put_char_at(i, SCREEN_HEIGHT - 1, ' ', (HEADER_BG << 4) | HEADER_FG);
    }
    put_string_at(2, SCREEN_HEIGHT - 1, "ENTER=Continue", (HEADER_BG << 4) | HEADER_FG);
    
    while (1) {
        if (kbhit()) {
            int key = getch();
            if (key == 13) {
                break;
            } else if (key == 0) {
                key = getch();
                if (key == 0x3B) {
                    display_help_screens("completion");
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                }
            } else if (key == 27) {
                if (display_exit_confirmation()) {
                    exit(0);
                }
            }
        }
        delay(50);
    }
}
