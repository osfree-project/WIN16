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
#include "video.h"
#include "log.h"
#include "inf_data.h"
#include "machine_list.h"
#include "display_list.h"
#include "mouse_list.h"
#include "kbdtype_list.h"
#include "kbdtable_list.h"
#include "language_list.h"
#include "network_list.h"
#include "system_info.h"
#include "disk_list.h"

/*!
 * @brief Displays the "Reading SETUP.INF..." loading screen.
 *
 * Clears the screen, draws the standard header, and shows a single
 * status message in the footer. No user interaction is required.
 */
void setup_loading_screen(void) {
    clear_screen_direct();
    draw_standard_header();
    draw_standard_footer();
    put_string_at(2, SCREEN_HEIGHT - 1, "Reading SETUP.INF...", (HEADER_BG << 4) | HEADER_FG);
}

/*!
/*!
 * @brief Displays the Setup welcome screen and waits for the user.
 *
 * Shows the introductory text with a left-side stage indicator panel
 * and waits for ENTER to proceed, F1 for help, F3/ESC for exit
 * confirmation. Loops until the user chooses to continue.
 */
void setup_welcome(void) {
    int key;
    int done = 0;
    
    clear_screen();
    draw_stage_panel(0); 
    
    put_string_at(24, 5,  "Welcome to Setup.", (MAIN_BG << 4) | WHITE);
    put_string_at(24, 7,  "The Setup program for " VENDOR_NAME " " PRODUCT_NAME " " PRODUCT_VERSION " prepares " PRODUCT_NAME, (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 8,  "to run on your computer. Each Setup screen has basic", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 9,  "instructions for completing a step of the installation.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 10, "If you want additional information and instructions", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 11, "about a screen or option, please press the Help key, F1.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 13, "To learn how to use " PRODUCT_NAME " Setup, press F1.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 15, "To install " PRODUCT_NAME " on your computer now, press ENTER.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 17, "To exit Setup without installing " PRODUCT_NAME ", press F3.", (MAIN_BG << 4) | MAIN_FG);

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
@def SETUP_TYPE_COUNT
@brief Number of installation types offered by setup_type_menu().
Index order matches setup_type_titles and setup_type_desc:
0 = Express, 1 = Custom, 2 = Minimum.
*/
#define SETUP_TYPE_COUNT 3

/*!
@brief Titles of the installation types, indexed by setup type id.
Drawn as the selectable rows of the setup type screen.
*/
static const char *setup_type_titles[SETUP_TYPE_COUNT] = {
    "Express Setup (recommended)",
    "Custom Setup",
    "Minimum Setup"
};

/*!
@brief Two-line descriptions of the installation types.
Indexed [setup type id][description line]; drawn under the matching
entry of setup_type_titles in the MAIN colour pair.
*/
static const char *setup_type_desc[SETUP_TYPE_COUNT][2] = {
    {
        "Setup detects your hardware and installs the",
        "most common components with default settings."
    },
    {
        "For experienced users. You select the components",
        "and change the configuration settings yourself."
    },
    {
        "Installs only the files needed to run " PRODUCT_NAME ".",
        "Use this option when disk space is limited."
    }
};

/*!
@brief Paints the static part of the setup type screen.
Clears the screen, draws the header and footer bands, the content pane
and the left stage panel with "Setup Type" marked as the current stage,
then prints the introductory line and the navigation hints. The panel is
drawn after the header because draw_standard_header() repaints rows 0-3
and would otherwise erase the panel title on row 3. The selectable rows
are drawn separately by draw_setup_type_options().
*/
static void draw_setup_type_layout(void)
{
    clear_screen();
    draw_stage_panel(1);
    put_string_at(24, 5, "Select the type of installation you want:",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 20, "Use the UP and DOWN ARROW keys to select an option,",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 21, "then press ENTER to continue.",
                  (MAIN_BG << 4) | MAIN_FG);
}

/*!
@brief Draws the installation type rows and moves the highlight.
The selected entry gets a '>' marker and the HIGHLIGHT colour pair over
the whole bar; the remaining entries use the MAIN pair. Descriptions are
always drawn in the MAIN pair on the two rows below their title. Rows are
fully padded before printing, so no stale glyph survives a highlight move.
@param[in] selected Index of the highlighted entry (0..SETUP_TYPE_COUNT-1).
*/
static void draw_setup_type_options(int selected)
{
    int i;
    int j;
    int row;
    int attr;
    int bar_x = 24;
    int bar_w = 54;
    int title_x = 26;
    int first_row = 7;
    int row_step = 4;

    for (i = 0; i < SETUP_TYPE_COUNT; i++) {
        row = first_row + i * row_step;
        attr = (i == selected) ? ((HIGHLIGHT_BG << 4) | HIGHLIGHT_FG)
                               : ((MAIN_BG << 4) | MAIN_FG);
        for (j = 0; j < bar_w; j++) {
            put_char_at(bar_x + j, row, ' ', attr);
        }
        put_char_at(bar_x, row, (i == selected) ? '>' : ' ', attr);
        put_string_at(title_x, row, setup_type_titles[i], attr);
        put_string_at(title_x, row + 1, setup_type_desc[i][0], (MAIN_BG << 4) | MAIN_FG);
        put_string_at(title_x, row + 2, setup_type_desc[i][1], (MAIN_BG << 4) | MAIN_FG);
    }
}

/*!
@brief Displays the setup type selection screen and waits for the user.
The user can choose Express, Custom, or Minimum setup. ENTER confirms
the highlighted item. F1 shows setup-type help. F3 and ESC request
exit confirmation.
@return Selected setup type identifier.
@retval 0 Express setup selected.
@retval 1 Custom setup selected.
@retval 2 Minimum setup selected.
*/
int setup_type_menu(void)
{
    int selected = 0;
    int redraw = 1;
    int key;
    int done = 0;

    draw_setup_type_layout();
    while (!done) {
        if (redraw) {
            draw_setup_type_options(selected);
            redraw = 0;
        }
        if (kbhit()) {
            key = getch();
            if (key == 13) {
                done = 1;
            } else if (key == 27) {
                if (display_exit_confirmation()) {
                    exit(0);
                }
                draw_setup_type_layout();
                redraw = 1;
            } else if (key == 0) {
                key = getch();
                if (key == 72) {
                    if (selected > 0) {
                        selected--;
                        redraw = 1;
                    }
                } else if (key == 80) {
                    if (selected < SETUP_TYPE_COUNT - 1) {
                        selected++;
                        redraw = 1;
                    }
                } else if (key == 0x3B) {
                    display_help_screens("setup_type");
                    draw_setup_type_layout();
                    redraw = 1;
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                    draw_setup_type_layout();
                    redraw = 1;
                }
            }
        }
        delay(50);
    }
    return selected;
}

/*!
@brief Paints the static part of the directory-selection screen.
Clears the screen, draws the header and footer bands, the content pane
and the left stage panel with "Target Directory" marked as the current
stage, then prints the introductory text, the editing instructions and
the navigation hints. The panel is drawn after the header because
draw_standard_header() repaints rows 0-3 and would otherwise erase the
panel title on row 3. The input bar and the caret are drawn separately
by redraw_dir_field().
*/
static void draw_directory_layout(void)
{
    clear_screen();
    draw_stage_panel(2);
    put_string_at(24, 5, "Setup is ready to install " PRODUCT_NAME " into the following",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 6, "directory, which it will create on your hard disk:",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 10, "If you want to install " PRODUCT_NAME " in a different",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 11, "directory and/or drive, use the BACKSPACE key to erase",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 12, "the name shown above. Then type the name of the",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 13, "directory where you want to store your " PRODUCT_NAME " files.",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 15, "When the directory shown above is correctly named,",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 16, "press ENTER to continue Setup.",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 20, "Use LEFT/RIGHT, HOME/END, INS and DEL to edit the name,",
    (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 21, "then press ENTER to continue.",
    (MAIN_BG << 4) | MAIN_FG);
}

/*!
 * @brief Repaints the whole directory input row and positions the caret.
 *
 * Fills the bar with spaces, prints the current text starting at the
 * bar's first column and moves the hardware caret to @p pos. Repainting
 * the entire row on every edit guarantees that no stale glyph survives
 * behind the text.
 *
 * @param[in] field_x Left column of the input bar.
 * @param[in] field_w Width of the input bar in columns.
 * @param[in] field_y Row of the input bar.
 * @param[in] text    Current NUL-terminated field content. Not modified.
 * @param[in] pos     Caret index within @p text (0..strlen).
 */
static void redraw_dir_field(int field_x, int field_w, int field_y, const char *text, int pos) {
    int i;
    for (i = 0; i < field_w; i++) {
        put_char_at(field_x + i, field_y, ' ', (INPUT_BG << 4) | INPUT_FG);
    }
    put_string_at(field_x, field_y, text, (INPUT_BG << 4) | INPUT_FG);
    set_cursor_pos(field_x + pos, field_y);
}

/*!
@brief Displays the directory-selection screen with an editable input box.
Draws the standard layout with the left stage panel ("Target Directory"
is the current stage) and shows the installation directory taken from
g_config.windowsDir. The user edits it with a line editor: LEFT/RIGHT
move the caret, HOME/END jump to the ends, INS toggles insert/overwrite,
DEL deletes at the caret, BACKSPACE deletes before it, printable keys
insert or overwrite at the caret. The whole input row is repainted after
every edit, so no stale glyph can remain behind the text. ENTER confirms
the entry. F1 shows directory help, F3 and ESC request exit confirmation;
after help or a cancelled exit the layout, the input bar and the caret
shape are repainted.
@param[out] directory Buffer to receive the confirmed directory path.
                  Must be at least 80 bytes.
@note The caret is an underline in insert mode and a full block in
  overwrite mode; both shapes are provided by video.c. Editing is
  capped at the visible field width.
*/
void setup_directory_menu(char *directory) 
{
 char input[80];
 int pos;
 int len;
 int key;
 int done = 0;
 int redraw = 1;
 int insert_mode = 1;
 int field_x = 24;
 int field_w = 54;
 int field_y = 8;
 strcpy(input, g_config.windowsDir);
 len = strlen(input);
 pos = len;
 while (!done) {
     if (redraw) {
         draw_directory_layout();
         redraw_dir_field(field_x, field_w, field_y, input, pos);
         if (insert_mode) {
             show_cursor_underline();
         } else {
             show_cursor_block();
         }
         redraw = 0;
     }
     if (kbhit()) {
         key = getch();
         if (key == 13) {
             strcpy(directory, input);
             done = 1;
         } else if (key == 27) {
             if (display_exit_confirmation()) {
                 exit(0);
             }
             redraw = 1;
         } else if (key == 8) {
             if (pos > 0) {
                 memmove(input + pos - 1, input + pos, len - pos + 1);
                 pos--;
                 len--;
                 redraw_dir_field(field_x, field_w, field_y, input, pos);
             }
         } else if (key >= 32 && key <= 126) {
             if (insert_mode) {
                 if (len < field_w - 1) {
                     memmove(input + pos + 1, input + pos, len - pos + 1);
                     input[pos] = (char)key;
                     len++;
                     pos++;
                     redraw_dir_field(field_x, field_w, field_y, input, pos);
                 }
             } else {
                 if (pos < field_w - 1) {
                     input[pos] = (char)key;
                     if (pos == len) {
                         input[pos + 1] = '\0';
                         len++;
                     }
                     pos++;
                     redraw_dir_field(field_x, field_w, field_y, input, pos);
                 }
             }
         } else if (key == 0) {
             key = getch();
             if (key == 0x4B) {
                 if (pos > 0) {
                     pos--;
                     set_cursor_pos(field_x + pos, field_y);
                 }
             } else if (key == 0x4D) {
                 if (pos < len) {
                     pos++;
                     set_cursor_pos(field_x + pos, field_y);
                 }
             } else if (key == 0x47) {
                 pos = 0;
                 set_cursor_pos(field_x + pos, field_y);
             } else if (key == 0x4F) {
                 pos = len;
                 set_cursor_pos(field_x + pos, field_y);
             } else if (key == 0x53) {
                 if (pos < len) {
                     memmove(input + pos, input + pos + 1, len - pos);
                     len--;
                     redraw_dir_field(field_x, field_w, field_y, input, pos);
                 }
             } else if (key == 0x52) {
                 insert_mode = !insert_mode;
                 if (insert_mode) {
                     show_cursor_underline();
                 } else {
                     show_cursor_block();
                 }
             } else if (key == 0x3B) {
                 display_help_screens("directory");
                 redraw = 1;
             } else if (key == 0x3D) {
                 if (display_exit_confirmation()) {
                     exit(0);
                 }
                 redraw = 1;
             }
         }
     }
     delay(50);
 }
 hide_cursor();
}

/*!
 * @brief Prompts for a source disk or an alternate source path.
 *
 * Draws a centred box with the disk label taken from the disk list and
 * an editable input row. ENTER with an empty row confirms the physical
 * disk; ENTER with a typed path confirms that path instead of the disk
 * registry entry. LEFT/RIGHT/HOME/END move the caret, BACKSPACE and
 * printable keys edit the row, ESC or confirmed F3 cancels the copy
 * phase. The caret is hidden on exit.
 *
 * @param[in]  disk_char Disk identifier character whose label is shown.
 * @param[out] alt_path  Buffer receiving the typed path; emptied on
 *                       entry and on cancel. Not modified when the
 *                       caller passes NULL.
 * @param[in]  alt_size  Capacity of @p alt_path in bytes.
 * @return 1 when the user confirmed, 0 on cancel.
 * @retval 1 Continue with the disk or with the typed alternate path.
 * @retval 0 ESC pressed or exit confirmed; caller must abort copying.
 */
int prompt_for_disk_path(char disk_char, char *alt_path, int alt_size)
{
    char *label;
    char msg[80];
    int key;
    int pos;
    int len;
    int done;
    int result;
    int field_x = 20;
    int field_w = 40;
    int field_y = 13;

    if (alt_path != NULL && alt_size > 0) {
        alt_path[0] = '\0';
    }
    label = get_disk_label(disk_char);
    clear_screen();
    draw_box(10, 8, 60, 9);
    sprintf(msg, "Please insert the disk: %s",
            (label != NULL && label[0] != '\0') ? label : "unknown");
    put_string_at(12, 10, msg, (LIGHTGRAY << 4) | BLACK);
    put_string_at(12, 11, "into the drive, or type an alternate path:",
                  (LIGHTGRAY << 4) | BLACK);
    redraw_dir_field(field_x, field_w, field_y, alt_path, 0);
    put_string_at(12, 15, "ENTER=Continue  ESC=Cancel", (LIGHTGRAY << 4) | BLACK);
    show_cursor_underline();
    pos = 0;
    len = 0;
    done = 0;
    result = 0;
    while (!done) {
        if (kbhit()) {
            key = getch();
            if (key == 13) {
                result = 1;
                done = 1;
            } else if (key == 27) {
                result = 0;
                done = 1;
            } else if (key == 8) {
                if (pos > 0) {
                    memmove(alt_path + pos - 1, alt_path + pos, len - pos + 1);
                    pos--;
                    len--;
                    redraw_dir_field(field_x, field_w, field_y, alt_path, pos);
                }
            } else if (key >= 32 && key <= 126) {
                if (len < field_w - 1 && pos < field_w - 1) {
                    memmove(alt_path + pos + 1, alt_path + pos, len - pos + 1);
                    alt_path[pos] = (char)key;
                    len++;
                    pos++;
                    redraw_dir_field(field_x, field_w, field_y, alt_path, pos);
                }
            } else if (key == 0) {
                key = getch();
                if (key == 0x4B) {
                    if (pos > 0) {
                        pos--;
                        set_cursor_pos(field_x + pos, field_y);
                    }
                } else if (key == 0x4D) {
                    if (pos < len) {
                        pos++;
                        set_cursor_pos(field_x + pos, field_y);
                    }
                } else if (key == 0x47) {
                    pos = 0;
                    set_cursor_pos(field_x + pos, field_y);
                } else if (key == 0x4F) {
                    pos = len;
                    set_cursor_pos(field_x + pos, field_y);
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        result = 0;
                        done = 1;
                    }
                }
            }
        }
        delay(50);
    }
    hide_cursor();
    if (label != NULL) {
        free(label);
    }
    if (result == 0 && alt_path != NULL && alt_size > 0) {
        alt_path[0] = '\0';
    }
    return result;
}

/*!
@brief Row identifiers of the System Information screen.
Order matches the component list of the original Setup screen.
*/
enum sysinfo_row_id {
    SYSINFO_COMPUTER = 0,   /*!< [machine] */
    SYSINFO_DISPLAY  = 1,   /*!< [display] */
    SYSINFO_MOUSE    = 2,   /*!< [pointing.device] */
    SYSINFO_KEYBOARD = 3,   /*!< [keyboard.types] */
    SYSINFO_LAYOUT   = 4,   /*!< [keyboard.tables] */
    SYSINFO_LANGUAGE = 5,   /*!< [language] */
    SYSINFO_NETWORK  = 6,   /*!< [network] */
    SYSINFO_ROWS     = 7,   /*!< Number of component rows. */
    SYSINFO_NOCHANGE = 7    /*!< Trailing "No Changes" entry. */
};

/*!
@brief Geometry of the System Information screen.
Values live in the content pane right of the stage panel; a value wider
than SYSINFO_VAL_W continues on the following row.
*/
enum sysinfo_geom {
    SYSINFO_LABEL_X = 26,   /*!< Column of the row labels. */
    SYSINFO_VAL_X   = 43,   /*!< Column of the values and of the highlight bar. */
    SYSINFO_VAL_W   = 37,   /*!< Width of the value bar. */
    SYSINFO_FIRST_Y = 9,    /*!< Row of the first component. */
    SYSINFO_LAST_Y  = 19,   /*!< Lowest row allowed for "No Changes". */
    SYSINFO_POP_X   = 26,   /*!< Left column of the alternatives popup. */
    SYSINFO_POP_W   = 52,   /*!< Width of the alternatives popup. */
    SYSINFO_POP_VIS = 12    /*!< Visible option rows in the popup. */
};

/*!
@brief Labels of the component rows, in list order.
*/
static const char *sysinfo_labels[SYSINFO_ROWS] = {
    "Computer:",
    "Display:",
    "Mouse:",
    "Keyboard:",
    "Keyboard Layout:",
    "Language:",
    "Network:"
};

/*!
@brief Chosen option index of every component row.
*/
static int sysinfo_choice[SYSINFO_ROWS];

/*!
@brief Row of every component, recomputed from the option texts.
*/
static int sysinfo_row_y[SYSINFO_ROWS];

/*!
@brief Row of the "No Changes" entry, recomputed with sysinfo_row_y.
*/
static int sysinfo_nochange_y;

/*!
@brief Near copies of the values shown on the main list.
*/
static char sysinfo_value[SYSINFO_ROWS][80];

/*!
@brief Near copies of the option rows visible in the popup.
*/
static char sysinfo_pop_text[SYSINFO_POP_VIS][80];

/*!
@brief Screen cells saved underneath the alternatives popup.
*/
static struct ScreenChar sysinfo_pop_save[SYSINFO_POP_W * (SYSINFO_POP_VIS + 4)];

/*!
@brief Number of options offered for a component row.
@param[in] row Component identifier.
@return Entry count of the backing list.
@retval 0 The row is unknown or its list is empty.
*/
static int sysinfo_count(int row)
{
    switch (row) {
        case SYSINFO_COMPUTER:
            return machine_list_count();
        case SYSINFO_DISPLAY:
            return display_list_count();
        case SYSINFO_MOUSE:
            return mouse_list_count();
        case SYSINFO_KEYBOARD:
            return kbdtype_list_count();
        case SYSINFO_LAYOUT:
            return kbdtable_list_count();
        case SYSINFO_LANGUAGE:
            return language_list_count();
        case SYSINFO_NETWORK:
            return network_list_count();
        default:
            return 0;
    }
}

/*!
@brief Description shown to the user for one option.
@param[in] row   Component identifier.
@param[in] index Option index.
@return Far description string.
@retval NULL The row is unknown or the list has no such entry.
*/
static const char far *sysinfo_text(int row, int index)
{
    switch (row) {
        case SYSINFO_COMPUTER: {
            MachineEntry *entry = machine_list_get(index);
            return entry ? entry->description : NULL;
        }
        case SYSINFO_DISPLAY: {
            DisplayEntry *entry = display_list_get(index);
            return entry ? entry->description : NULL;
        }
        case SYSINFO_MOUSE: {
            MouseEntry *entry = mouse_list_get(index);
            return entry ? entry->description : NULL;
        }
        case SYSINFO_KEYBOARD: {
            KbdTypeEntry *entry = kbdtype_list_get(index);
            return entry ? entry->description : NULL;
        }
        case SYSINFO_LAYOUT: {
            KbdTableEntry *entry = kbdtable_list_get(index);
            return entry ? entry->description : NULL;
        }
        case SYSINFO_LANGUAGE: {
            LanguageEntry *e = language_list_get(index);
            return e ? e->name : NULL;
        }
        case SYSINFO_NETWORK: {
            NetworkEntry *entry = network_list_get(index);
            return entry ? entry->description : NULL;
        }
        default:
            return NULL;
    }
}

/*!
@brief INF key of one option, used to match the detected settings.
@param[in] row   Component identifier.
@param[in] index Option index.
@return Far key string.
@retval NULL The row is unknown or the list has no such entry.
*/
static const char far *sysinfo_key(int row, int index)
{
    switch (row) {
        case SYSINFO_COMPUTER: {
            MachineEntry *entry = machine_list_get(index);
            return entry ? entry->machine_id : NULL;
        }
        case SYSINFO_DISPLAY: {
            DisplayEntry *entry = display_list_get(index);
            return entry ? entry->name : NULL;
        }
        case SYSINFO_MOUSE: {
            MouseEntry *entry = mouse_list_get(index);
            return entry ? entry->name : NULL;
        }
        case SYSINFO_KEYBOARD: {
            KbdTypeEntry *entry = kbdtype_list_get(index);
            return entry ? entry->name : NULL;
        }
        case SYSINFO_LAYOUT: {
            KbdTableEntry *entry = kbdtable_list_get(index);
            return entry ? entry->name : NULL;
        }
        case SYSINFO_LANGUAGE: {
            LanguageEntry *e = language_list_get(index);
            return e ? e->name : NULL;
        }
        case SYSINFO_NETWORK: {
            NetworkEntry *entry = network_list_get(index);
            return entry ? entry->name : NULL;
        }
        default:
            return NULL;
    }
}

/*!
@brief Copies a far string into a near buffer, truncating to fit.
@param[out] dst      Near destination buffer.
@param[in]  dst_size Capacity of @p dst in bytes.
@param[in]  src      Far source string; NULL yields an empty string.
*/
static void sysinfo_copy(char *dst, int dst_size, const char far *src)
{
    unsigned int len;

    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    len = _fstrlen(src);
    if (len >= (unsigned int)dst_size) {
        len = (unsigned int)dst_size - 1;
    }
    _fstrncpy(dst, src, len);
    dst[len] = '\0';
}

/*!
@brief Finds an option by its INF key.
@param[in] row Component identifier.
@param[in] key Far key to look for; NULL selects the first option.
@return Matching option index.
@retval 0 The key is absent, NULL, or the list is empty.
*/
static int sysinfo_find(int row, const char far *key)
{
    const char far *entry_key;
    int count;
    int i;

    if (key == NULL) {
        return 0;
    }

    count = sysinfo_count(row);
    for (i = 0; i < count; i++) {
        entry_key = sysinfo_key(row, i);
        if (entry_key != NULL && _fstrcmp(entry_key, key) == 0) {
            return i;
        }
    }
    return 0;
}

/*!
@brief Returns the keyboard-table key of the selected keyboard type.
Falls back to the [data] default when the type carries no reference.
@return Far key into [keyboard.tables].
@retval NULL Neither the type reference nor the default exists.
*/
static const char far *sysinfo_layout_key(void)
{
    KbdTypeEntry *type;

    type = kbdtype_list_get(sysinfo_choice[SYSINFO_KEYBOARD]);
    if (type != NULL && type->dll != NULL) {
        return type->dll;
    }
    return g_data.defkeydll;
}

/*!
@brief Derives display, mouse, keyboard and layout from the computer row.
Follows the machine -> kbd_type -> keyboard.tables chain; the language
and network rows keep their own sources.
*/
static void sysinfo_apply_machine(void)
{
    MachineEntry *machine;

    machine = machine_list_get(sysinfo_choice[SYSINFO_COMPUTER]);
    if (machine != NULL) {
        sysinfo_choice[SYSINFO_DISPLAY] =
            sysinfo_find(SYSINFO_DISPLAY, machine->disp_drv);
        sysinfo_choice[SYSINFO_MOUSE] =
            sysinfo_find(SYSINFO_MOUSE, machine->mouse_drv);
        sysinfo_choice[SYSINFO_KEYBOARD] =
            sysinfo_find(SYSINFO_KEYBOARD, machine->kbd_type);
    }
    sysinfo_choice[SYSINFO_LAYOUT] =
        sysinfo_find(SYSINFO_LAYOUT, sysinfo_layout_key());
}

/*!
 * @brief Presets every row from detection and from the [data] defaults.
 *
 * The computer row comes from the machine detection, the display and
 * mouse rows are overridden by the hardware probes detect_display_id()
 * and detect_mouse_id() when they answer, and the keyboard layout,
 * language and network rows keep their INF-derived sources.
 */
static void sysinfo_init_choices(void)
{
    const char *detected;
    int i;

    for (i = 0; i < SYSINFO_ROWS; i++) {
        sysinfo_choice[i] = 0;
    }

    if (g_config.selected_machine >= 0 &&
        g_config.selected_machine < machine_list_count()) {
        sysinfo_choice[SYSINFO_COMPUTER] = g_config.selected_machine;
    }

    sysinfo_apply_machine();

    detected = detect_display_id();
    if (detected != NULL) {
        sysinfo_choice[SYSINFO_DISPLAY] =
            sysinfo_find(SYSINFO_DISPLAY, (const char far *)detected);
    }

    sysinfo_choice[SYSINFO_MOUSE] =
        sysinfo_find(SYSINFO_MOUSE, (const char far *)detect_mouse_id());

    sysinfo_choice[SYSINFO_LANGUAGE] =
        sysinfo_find(SYSINFO_LANGUAGE, g_data.deflang);
    sysinfo_choice[SYSINFO_NETWORK] =
        sysinfo_find(SYSINFO_NETWORK, (const char far *)g_config.selected_network);
}

/*!
@brief Computes the row of every component from its longest option.
A row whose longest description exceeds the value bar gets two rows, so
the layout never shifts when the user picks a different option. When the
result would push "No Changes" below SYSINFO_LAST_Y, every row collapses
to a single row and overlong values are clipped instead.
*/
static void sysinfo_layout_rows(void)
{
    const char far *text;
    int height[SYSINFO_ROWS];
    int count;
    int i;
    int j;
    int y;

    for (i = 0; i < SYSINFO_ROWS; i++) {
        height[i] = 1;
        count = sysinfo_count(i);
        for (j = 0; j < count; j++) {
            text = sysinfo_text(i, j);
            if (text != NULL && _fstrlen(text) > (unsigned int)SYSINFO_VAL_W) {
                height[i] = 2;
                break;
            }
        }
    }

    y = SYSINFO_FIRST_Y;
    for (i = 0; i < SYSINFO_ROWS; i++) {
        y += height[i];
    }
    if (y + 1 > SYSINFO_LAST_Y) {
        for (i = 0; i < SYSINFO_ROWS; i++) {
            height[i] = 1;
        }
    }

    y = SYSINFO_FIRST_Y;
    for (i = 0; i < SYSINFO_ROWS; i++) {
        sysinfo_row_y[i] = y;
        y += height[i];
    }
    sysinfo_nochange_y = y + 1;
}

/*!
@brief Paints the static part of the System Information screen.
Draws the header, footer, content pane and the stage panel with
"Configuration" as the current stage, then the introductory paragraph
and the instructions. The panel is drawn after the header because
draw_standard_header() repaints rows 0-3.
*/
static void draw_sysinfo_layout(void)
{
    clear_screen();
    draw_stage_panel(3);

    put_string_at(24, 4, "Setup has determined that your system includes the",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 5, "following hardware and software components. If your",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 6, "computer or network appears on the Hardware",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 7, "Compatibility List with an asterisk, press F1 for Help.",
                  (MAIN_BG << 4) | MAIN_FG);

    put_string_at(24, 20, "If all the items in the list are correct, press ENTER to",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 21, "indicate \"No Changes.\" To change an item, use the UP or",
                  (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 22, "DOWN ARROW key, then press ENTER to see the options.",
                  (MAIN_BG << 4) | MAIN_FG);
}

/*!
@brief Draws the component rows, the "No Changes" row and the highlight.
Each value bar is padded before printing, so neither a highlight move
nor a shorter value can leave a stale glyph. An overlong value is split
at its last fitting space and continued on the next row, which is
cleared first. Empty lists print a placeholder instead of a value.
@param[in] selected Highlighted row (0..SYSINFO_ROWS, SYSINFO_NOCHANGE
           for the trailing entry).
*/
static void draw_sysinfo_items(int selected)
{
    const char far *far_text;
    const char *value;
    const char *rest;
    int attr;
    int row;
    int len;
    int split;
    int i;
    int j;

    for (i = 0; i < SYSINFO_ROWS; i++) {
        row = sysinfo_row_y[i];
        far_text = sysinfo_text(i, sysinfo_choice[i]);
        sysinfo_copy(sysinfo_value[i], sizeof(sysinfo_value[i]), far_text);

        value = sysinfo_value[i];
        if (sysinfo_count(i) == 0) {
            value = "(not available)";
        }

        if (i == selected) {
            attr = (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG;
        } else {
            attr = (MAIN_BG << 4) | MAIN_FG;
        }

        for (j = 0; j < SYSINFO_VAL_W; j++) {
            put_char_at(SYSINFO_VAL_X + j, row, ' ', attr);
            put_char_at(SYSINFO_VAL_X + j, row + 1, ' ', (MAIN_BG << 4) | MAIN_FG);
        }

        put_string_at(SYSINFO_LABEL_X, row, sysinfo_labels[i],
                      (MAIN_BG << 4) | MAIN_FG);

        len = (int)strlen(value);
        if (len > SYSINFO_VAL_W) {
            split = SYSINFO_VAL_W;
            while (split > 0 && value[split] != ' ') {
                split--;
            }
            if (split == 0) {
                split = SYSINFO_VAL_W;
                rest = value + split;
            } else {
                rest = value + split + 1;
            }
            for (j = 0; j < split; j++) {
                put_char_at(SYSINFO_VAL_X + j, row, value[j], attr);
            }
            put_string_at(SYSINFO_VAL_X, row + 1, rest, (MAIN_BG << 4) | MAIN_FG);
        } else {
            put_string_at(SYSINFO_VAL_X, row, value, attr);
        }
    }

    row = sysinfo_nochange_y;
    if (selected == SYSINFO_NOCHANGE) {
        attr = (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG;
    } else {
        attr = (MAIN_BG << 4) | MAIN_FG;
    }

    for (j = 0; j < SYSINFO_VAL_W; j++) {
        put_char_at(SYSINFO_VAL_X + j, row, ' ', attr);
    }

    put_string_at(SYSINFO_LABEL_X, row, "No Changes:", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(SYSINFO_VAL_X, row, "The above list matches my computer.", attr);
}

/*!
@brief Opens the alternatives list of one component and returns a choice.
Saves the covered screen area, draws a centred box and scrolls the option
window so the highlight stays visible. UP/DOWN move by one, HOME/END jump
to the ends, ENTER accepts, ESC keeps the previous option, F1 shows the
configuration help and F3 requests exit confirmation.
@param[in] row     Component identifier.
@param[in] current Option index highlighted when the list opens.
@return Chosen option index, or @p current when ESC was pressed.
*/
static int sysinfo_pick(int row, int current)
{
    char title[32];
    int count;
    int visible;
    int height;
    int x;
    int y;
    int top;
    int sel;
    int result;
    int redraw;
    int done;
    int key;
    int len;
    int line;
    int attr;
    int i;
    int j;

    count = sysinfo_count(row);
    if (count <= 0) {
        return current;
    }

    visible = (count < SYSINFO_POP_VIS) ? count : SYSINFO_POP_VIS;
    height = visible + 4;
    x = SYSINFO_POP_X;
    y = (SCREEN_HEIGHT - height) / 2;
    sel = current;
    result = current;
    top = 0;
    redraw = 1;
    done = 0;

    len = (int)strlen(sysinfo_labels[row]);
    if (len > 0 && sysinfo_labels[row][len - 1] == ':') {
        len--;
    }
    if (len > (int)sizeof(title) - 1) {
        len = (int)sizeof(title) - 1;
    }
    memcpy(title, sysinfo_labels[row], (size_t)len);
    title[len] = '\0';

    save_screen_area(x, y, SYSINFO_POP_W, height, sysinfo_pop_save);

    while (!done) {
        if (redraw) {
            if (sel < top) {
                top = sel;
            }
            if (sel >= top + visible) {
                top = sel - visible + 1;
            }

            draw_box(x, y, SYSINFO_POP_W, height);
            put_string_at(x + (SYSINFO_POP_W - (int)strlen(title)) / 2, y, title,
                          (LIGHTGRAY << 4) | BLACK);

            for (i = 0; i < visible; i++) {
                line = y + 2 + i;
                sysinfo_copy(sysinfo_pop_text[i], sizeof(sysinfo_pop_text[i]),
                             sysinfo_text(row, top + i));

                if (top + i == sel) {
                    attr = (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG;
                } else {
                    attr = (LIGHTGRAY << 4) | BLACK;
                }

                for (j = 0; j < SYSINFO_POP_W - 2; j++) {
                    put_char_at(x + 1 + j, line, ' ', attr);
                }
                put_string_at(x + 2, line, sysinfo_pop_text[i], attr);
            }

            put_string_at(x + (SYSINFO_POP_W - 24) / 2, y + height - 2,
                          "ENTER=Select  ESC=Cancel", (LIGHTGRAY << 4) | BLACK);
            redraw = 0;
        }

        if (kbhit()) {
            key = getch();
            if (key == 13) {
                result = sel;
                done = 1;
            } else if (key == 27) {
                done = 1;
            } else if (key == 0) {
                key = getch();
                if (key == 72) {
                    if (sel > 0) {
                        sel--;
                        redraw = 1;
                    }
                } else if (key == 80) {
                    if (sel < count - 1) {
                        sel++;
                        redraw = 1;
                    }
                } else if (key == 0x47) {
                    sel = 0;
                    redraw = 1;
                } else if (key == 0x4F) {
                    sel = count - 1;
                    redraw = 1;
                } else if (key == 0x3B) {
                    display_help_screens("configuration");
                    redraw = 1;
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                    redraw = 1;
                }
            }
        }
        delay(50);
    }

    restore_screen_area(x, y, SYSINFO_POP_W, height, sysinfo_pop_save);
    return result;
}

/*!
@brief Displays the System Information screen and waits for confirmation.
Shows the components detected from SETUP.INF and lets the user correct
them. UP/DOWN move the highlight over the seven components and the
trailing "No Changes" entry, HOME/END jump to the first and last row.
ENTER on a component opens its alternatives; changing the computer
re-derives display, mouse, keyboard and layout. ENTER on "No Changes"
accepts the list, stores the computer index in g_config.selected_machine
and returns. F1 shows help, F3 and ESC request exit confirmation.
@param[in] windows_dir Confirmed installation directory, logged on accept.
@param[in] setup_type  Setup type label, logged on accept.
*/
void display_configuration_confirmation(const char *windows_dir,
                                        const char *setup_type)
{
    int selected;
    int redraw;
    int done;
    int key;

    sysinfo_init_choices();
    sysinfo_layout_rows();

    selected = SYSINFO_NOCHANGE;
    redraw = 1;
    done = 0;

    draw_sysinfo_layout();

    while (!done) {
        if (redraw) {
            draw_sysinfo_items(selected);
            redraw = 0;
        }

        if (kbhit()) {
            key = getch();
            if (key == 13) {
                if (selected == SYSINFO_NOCHANGE) {
                    g_config.selected_machine = sysinfo_choice[SYSINFO_COMPUTER];
                    log_message("System Information accepted: dir=%s, type=%s, machine=%d",
                                windows_dir, setup_type, g_config.selected_machine);
                    done = 1;
                } else if (sysinfo_count(selected) > 0) {
                    sysinfo_choice[selected] =
                        sysinfo_pick(selected, sysinfo_choice[selected]);
                    if (selected == SYSINFO_COMPUTER) {
                        sysinfo_apply_machine();
                    }
                    sysinfo_layout_rows();
                    draw_sysinfo_layout();
                    redraw = 1;
                }
            } else if (key == 27) {
                if (display_exit_confirmation()) {
                    exit(0);
                }
                draw_sysinfo_layout();
                redraw = 1;
            } else if (key == 0) {
                key = getch();
                if (key == 72) {
                    if (selected > 0) {
                        selected--;
                        redraw = 1;
                    }
                } else if (key == 80) {
                    if (selected < SYSINFO_NOCHANGE) {
                        selected++;
                        redraw = 1;
                    }
                } else if (key == 0x47) {
                    selected = 0;
                    redraw = 1;
                } else if (key == 0x4F) {
                    selected = SYSINFO_NOCHANGE;
                    redraw = 1;
                } else if (key == 0x3B) {
                    display_help_screens("configuration");
                    draw_sysinfo_layout();
                    redraw = 1;
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        exit(0);
                    }
                    draw_sysinfo_layout();
                    redraw = 1;
                }
            }
        }
        delay(50);
    }
}

/*!
 * @brief Displays the "Setup is complete" screen and waits for ENTER.
 *
 * Draws the stage panel with "Complete" as the current stage, then
 * instructs the user to remove disks and press ENTER to start Janus.
 * The footer is repainted with a single ENTER=Continue hint.
 * F1 shows help, F3/ESC opens exit confirmation.
 */
void display_completion_screen(void) {
    clear_screen();
    draw_stage_panel(5);
    put_string_at(24, 10, "Setup is complete.", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 12, "Please remove any disks from your drives and", (MAIN_BG << 4) | MAIN_FG);
    put_string_at(24, 13, "press ENTER to start " PRODUCT_NAME " and continue Setup.", (MAIN_BG << 4) | MAIN_FG);
    draw_standard_footer();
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

/*!
 * @brief Returns the INF key of the confirmed display selection.
 *
 * Reads the static selection array left behind by
 * display_configuration_confirmation(). The far name of the selected
 * display entry is copied into a static near buffer on every call, so
 * the returned pointer stays valid until the next call.
 *
 * @return Near pointer to a static buffer holding the display key.
 * @retval "" The display list is empty or the selected entry has no name.
 */
const char *sysinfo_get_display_key(void)
{
    static char key[64];
    DisplayEntry *entry;

    key[0] = '\0';
    entry = display_list_get(sysinfo_choice[SYSINFO_DISPLAY]);
    if (entry != NULL && entry->name != NULL) {
        sysinfo_copy(key, sizeof(key), entry->name);
    }
    return key;
}

/*!
 * @brief Copies the confirmed display and mouse driver file names.
 *
 * Takes the driver_file field of the confirmed display and mouse
 * selections, strips the source-disk prefix and copies the plain file
 * names into the caller buffers. A buffer receives an empty string
 * when the corresponding list is empty, the entry is absent or the
 * field is NULL.
 *
 * @param[out] display_drv Buffer for the display driver file name.
 * @param[in]  display_size Capacity of @p display_drv in bytes.
 * @param[out] mouse_drv    Buffer for the mouse driver file name.
 * @param[in]  mouse_size   Capacity of @p mouse_drv in bytes.
 */
void sysinfo_get_confirmed_drivers(char *display_drv, int display_size,
                                   char *mouse_drv, int mouse_size)
{
    DisplayEntry *display;
    MouseEntry *mouse;
    char work[128];

    if (display_drv != NULL && display_size > 0) {
        display_drv[0] = '\0';
        display = display_list_get(sysinfo_choice[SYSINFO_DISPLAY]);
        if (display != NULL && display->driver_file != NULL) {
            sysinfo_copy(work, sizeof(work), display->driver_file);
            remove_disk_prefix(work);
            strncpy(display_drv, work, (size_t)(display_size - 1));
            display_drv[display_size - 1] = '\0';
        }
    }
    if (mouse_drv != NULL && mouse_size > 0) {
        mouse_drv[0] = '\0';
        mouse = mouse_list_get(sysinfo_choice[SYSINFO_MOUSE]);
        if (mouse != NULL && mouse->driver_file != NULL) {
            sysinfo_copy(work, sizeof(work), mouse->driver_file);
            remove_disk_prefix(work);
            strncpy(mouse_drv, work, (size_t)(mouse_size - 1));
            mouse_drv[mouse_size - 1] = '\0';
        }
    }
}
