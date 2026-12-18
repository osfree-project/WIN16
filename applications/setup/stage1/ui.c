/*! @file
 *  @brief Stage 1 console UI for osFree Janus Setup.
 *
 *  Direct video output at 0xB8000 (text mode 80x25): screen clear, header
 *  and footer bands, box drawing, centred text, progress bar, interactive
 *  menu (ENTER/ESC/arrows, F1=Help, F3=Exit), help dispatch and disk-prompt
 *  dialog. Runs in DOS real mode as part of the Win16 (Janus) personality.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <conio.h>
#include <dos.h>
#include "ui.h"
#include "resources.h"
#include "help.h"
#include "video.h"
#include "dialog.h"
#include "disk_list.h"

/*! @brief Initialise the UI: switch to 80x25 text mode (int 10h, ah=00, al=3),
 *  hide the cursor (int 10h, ah=01, ch=0x20) and clear the screen to the
 *  MAIN colour via clear_screen_direct. Called once from setup.c main.
 */
void init_ui(void) {
    set_video_mode(3);
    hide_cursor();
    clear_screen_direct();
}

/*! @brief Draw the fixed header band: print "Janus Setup" at (1, 1) and a
 *  horizontal box-drawing line (0xCD repeated) on row 2, both in the
 *  MAIN_BG/MAIN_FG colour pair. Row 0 is left to display_header.
 */
void draw_standard_header(void) {
    int i;
    const char *title = "Janus Setup";
    
    put_string_at(1, 1, title, (MAIN_BG << 4) | MAIN_FG);
    put_string_at(0, 2, "\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd", (MAIN_BG << 4) | MAIN_FG);
}

/*! @brief Draw the fixed footer band: clear row SCREEN_HEIGHT-1 with spaces
 *  in HEADER_BG/HEADER_FG, print "ENTER=Continue  F1=Help  F3=Exit" at
 *  x=3 and the 0xB3 separator at x=50, same colour pair.
 */
void draw_standard_footer(void) {
    int i;
    const char *footer = "ENTER=Continue  F1=Help  F3=Exit";
    
    for (i = 0; i < SCREEN_WIDTH; i++) {
        put_char_at(i, SCREEN_HEIGHT - 1, ' ', (HEADER_BG << 4) | HEADER_FG);
    }
    
    put_string_at(3, SCREEN_HEIGHT - 1, footer, (HEADER_BG << 4) | HEADER_FG);
    put_string_at(50, SCREEN_HEIGHT - 1, "\xb3", (HEADER_BG << 4) | HEADER_FG);
}

/*! @brief Fill the content pane (rows 1 to SCREEN_HEIGHT-2 inclusive) with
 *  space characters in the MAIN colour; header row 0 and footer row are
 *  left untouched. Used as the blank background before a screen redraw.
 */
void draw_main_content_area(void) {
    int i, j;
    
    for (i = 1; i < SCREEN_HEIGHT - 1; i++) {
        for (j = 0; j < SCREEN_WIDTH; j++) {
            put_char_at(j, i, ' ', (MAIN_BG << 4) | MAIN_FG);
        }
    }
}

/*! @brief Convenience composite: draw the standard header band and then the
 *  standard footer band. Equivalent to calling the two functions in order.
 */
void draw_header_footer(void) {
    draw_standard_header();
    draw_standard_footer();
}

/*! @brief Clear the whole screen: direct video fill (clear_screen_direct)
 *  then redraw the header and footer bands (draw_header_footer). Full
 *  reset between setup screens.
 */
void clear_screen(void) {
    clear_screen_direct();
    draw_header_footer();
}

/*! @brief Draw a single-line box clipped to the screen: top corners 218/191,
 *  bottom corners 192/217, horizontal edges 196, vertical edges 179.
 *  @param [in] x Left column of the box; negative values clamp to 0.
 *  @param [in] y Top row of the box; negative values clamp to 0.
 *  @param [in] width Box width in characters; reduced so x+width fits
 *             SCREEN_WIDTH (a resulting width of 0 returns without drawing).
 *  @param [in] height Box height in rows; reduced so y+height fits
 *             SCREEN_HEIGHT (a resulting height of 0 returns without drawing).
 *  Colour is hardcoded (LIGHTGRAY<<4)|BLACK — the box ignores MAIN_BG/HEADER_BG
 *  by current code, not by omission.
 */
void draw_box(int x, int y, int width, int height) {
    int i, j;
    
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + width > SCREEN_WIDTH) width = SCREEN_WIDTH - x;
    if (y + height > SCREEN_HEIGHT) height = SCREEN_HEIGHT - y;
    if (width <= 0 || height <= 0) return;
    
    put_char_at(x, y, 218, (LIGHTGRAY << 4) | BLACK);
    for (i = 1; i < width - 1; i++) {
        put_char_at(x + i, y, 196, (LIGHTGRAY << 4) | BLACK);
    }
    put_char_at(x + width - 1, y, 191, (LIGHTGRAY << 4) | BLACK);
    
    for (i = y + 1; i < y + height - 1; i++) {
        put_char_at(x, i, 179, (LIGHTGRAY << 4) | BLACK);
        for (j = x + 1; j < x + width - 1; j++) {
            put_char_at(j, i, ' ', (LIGHTGRAY << 4) | BLACK);
        }
        put_char_at(x + width - 1, i, 179, (LIGHTGRAY << 4) | BLACK);
    }
    
    put_char_at(x, y + height - 1, 192, (LIGHTGRAY << 4) | BLACK);
    for (i = 1; i < width - 1; i++) {
        put_char_at(x + i, y + height - 1, 196, (LIGHTGRAY << 4) | BLACK);
    }
    put_char_at(x + width - 1, y + height - 1, 217, (LIGHTGRAY << 4) | BLACK);
}

/*! @brief Print `text` centred on row `y` in the MAIN colour.
 *  @param [in] y Row to print on; passed through unchanged (no vertical
 *             clipping by this function).
 *  @param [in] text String to centre; truncated to SCREEN_WIDTH before
 *             centring if longer. Not modified.
 */
void center_text(int y, const char *text) {
    int len;
    int x;
    
    len = strlen(text);
    if (len > SCREEN_WIDTH) {
        len = SCREEN_WIDTH;
    }
    x = (SCREEN_WIDTH - len) / 2;
    put_string_at(x, y, text, (MAIN_BG << 4) | MAIN_FG);
}

/*! @brief Paint a full-width header row (row 0) in HEADER_BG/HEADER_FG with
 *  `title` centred on the row.
 *  @param [in] title Title string centred on row 0; overwrites whatever the
 *             standard header band drew on row 0 (rows 1-2 untouched). Not
 *             modified.
 */
void display_header(const char *title) {
    int i;
    
    for (i = 0; i < SCREEN_WIDTH; i++) {
        put_char_at(i, 0, ' ', (HEADER_BG << 4) | HEADER_FG);
    }
    
    put_string_at((SCREEN_WIDTH - strlen(title)) / 2, 0, title, (HEADER_BG << 4) | HEADER_FG);
}

/*! @brief Draw a 50-character progress bar centred on row 10: filled
 *  portion as 219-blocks (BLUE on WHITE), remainder as 176-blocks
 *  (LIGHTGRAY on BLACK), followed by a " %3d%%" label. Rows 10-14 are
 *  cleared to the MAIN colour first.
 *  @param [in] current Numerator: items processed so far. Values above
 *             `total` overflow the percent label only via integer division
 *             (no clamp — no write to the caller's variable).
 *  @param [in] total Denominator (total item count). 0 is guarded before
 *             the division (percent = 0, no divide-by-zero).
 *  @param [in] description Label printed at (8, 10) above the bar. Not
 *             modified.
 */
void display_progress(int current, int total, const char *description) {
    int y = 10;
    int barWidth = 50;
    int x;
    int percent;
    int bars;
    char percentStr[10];
    int i, j;
    
    x = (SCREEN_WIDTH - barWidth) / 2;
    percent = total > 0 ? (current * 100) / total : 0;
    bars = (percent * barWidth) / 100;
    
    for (i = 0; i < 5; i++) {
        for (j = 0; j < SCREEN_WIDTH; j++) {
            put_char_at(j, y + i, ' ', (MAIN_BG << 4) | MAIN_FG);
        }
    }
    
    put_string_at(8, y, description, (MAIN_BG << 4) | MAIN_FG);
    
    put_char_at(x, y + 2, '[', (MAIN_BG << 4) | MAIN_FG);
    
    for (i = 0; i < bars; i++) {
        put_char_at(x + 1 + i, y + 2, 219, (BLUE << 4) | WHITE);
    }
    
    for (i = bars; i < barWidth; i++) {
        put_char_at(x + 1 + i, y + 2, 176, (LIGHTGRAY << 4) | BLACK);
    }
    
    put_char_at(x + barWidth + 1, y + 2, ']', (MAIN_BG << 4) | MAIN_FG);
    
    sprintf(percentStr, " %3d%%", percent);
    put_string_at(x + barWidth + 2, y + 2, percentStr, (MAIN_BG << 4) | MAIN_FG);
}

/*! @brief Run an interactive menu inside a drawn box: arrow keys (72/80)
 *  move the highlight, clamped to 0..item_count-1; ENTER returns the
 *  selected index; ESC returns -1; F3 (0x3D) asks exit confirmation and
 *  returns -2 (caller expected to exit); F1 (0x3B) shows help for `topic`
 *  and redraws. Busy-waits on kbhit with delay(50); redraw only on change
 *  (flag `redraw`).
 *  @param [in] x Left column of the menu box (clipped like draw_box).
 *  @param [in] y Top row of the menu box (clipped like draw_box).
 *  @param [in] width Menu box width in characters (shrunk to fit
 *             SCREEN_WIDTH).
 *  @param [in] height Menu box height in rows (shrunk to fit
 *             SCREEN_HEIGHT).
 *  @param [in] title Menu title centred on the box top row. Not modified.
 *  @param [in] items Array of item_count plain char* strings; drawn with
 *             "  " (unselected) or "> " (selected) prefix and space-padded
 *             to the box width. Read, never written through the pointer.
 *  @param [in] item_count Number of entries in `items`; 0 is not
 *             special-cased (draws an empty box, highlight clamps to 0).
 *  @return Menu exit value: a selected index on ENTER, or a negative code
 *          on the other three exits. The value is also the only channel
 *          for the F3-exit path (-2) — its caller is expected to exit.
 *  @retval 0..item_count-1 Index of the highlighted item (ENTER pressed;
 *          the value the caller acts on).
 *  @retval -1 ESC pressed: leave the menu without a selection.
 *  @retval -2 F3 pressed and exit confirmed in the confirmation dialog
 *          (display_exit_confirmation returned true); caller exits setup.
 */
int display_menu(int x, int y, int width, int height, const char *title,
                 char **items, int item_count) {
    int key = 0;
    int selected = 0;
    int redraw = 1;
    int i, j;
    int item_x, item_y, len;
    int result = -1;
    
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + width > SCREEN_WIDTH) width = SCREEN_WIDTH - x;
    if (y + height > SCREEN_HEIGHT) height = SCREEN_HEIGHT - y;
    if (width <= 0 || height <= 0) return -1;
    
    while (1) {
        if (redraw) {
            for (i = y; i < y + height; i++) {
                for (j = 0; j < SCREEN_WIDTH; j++) {
                    put_char_at(j, i, ' ', (MAIN_BG << 4) | MAIN_FG);
                }
            }
            
            draw_box(x, y, width, height);
            
            put_string_at((SCREEN_WIDTH - strlen(title)) / 2, y, title, (LIGHTGRAY << 4) | BLACK);
            
            for (i = 0; i < item_count; i++) {
                item_x = x + 2;
                item_y = y + 2 + i;
                
                if (i == selected) {
                    put_string_at(item_x, item_y, "> ", (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG);
                    put_string_at(item_x + 2, item_y, items[i], (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG);
                    
                    len = strlen(items[i]) + 2;
                    for (j = len; j < width - 4; j++) {
                        put_char_at(item_x + j, item_y, ' ', (HIGHLIGHT_BG << 4) | HIGHLIGHT_FG);
                    }
                } else {
                    put_string_at(item_x, item_y, "  ", (LIGHTGRAY << 4) | BLACK);
                    put_string_at(item_x + 2, item_y, items[i], (LIGHTGRAY << 4) | BLACK);
                }
            }
            
            redraw = 0;
        }
        
        if (kbhit()) {
            key = getch();
            
            if (key == 0) {
                key = getch();
                
                if (key == 72) {
                    if (selected > 0) {
                        selected--;
                        redraw = 1;
                    }
                } else if (key == 80) {
                    if (selected < item_count - 1) {
                        selected++;
                        redraw = 1;
                    }
                } else if (key == 0x3B) {
                    display_help_screens("menu");
                    redraw = 1;
                }
            } else if (key == 13) {
                result = selected;
                break;
            } else if (key == 27) {
                result = -1;
                break;
            } else if (key == 0x3D) {
                if (display_exit_confirmation()) {
                    result = -2;
                    break;
                }
                redraw = 1;
            }
        }
        
        delay(50);
    }
    
    return result;
}

/*! @brief Prompt to insert the diskette for drive `disk` ("Please insert
 *  the ..." message, with the disk label from get_disk_label) and return
 *  the dialog result (1 = diskette inserted / continue, 0 = cancel / exit;
 *  F1 = help topic "disk", F3 = exit confirmation, ESC = cancel).
 *  @param [in] disk Drive letter whose diskette is prompted for (e.g.
 *             'A'); passed to get_disk_label for the label shown in the
 *             dialog. Not modified.
 *  @return Dialog exit code: 1 (inserted/continue) or 0 (cancel/exit).
 *  @retval 1 Diskette inserted / continue: the caller proceeds with the
 *             disk in drive `disk`.
 *  @retval 0 Cancel or exit: the caller aborts the disk-prompt loop.
 */
int prompt_for_disk(char disk) {
    char message[256];
    int width = 60;
    int height = 8;
    int x = (SCREEN_WIDTH - width) / 2;
    int y = (SCREEN_HEIGHT - height) / 2;
    char* insert_disk = "Please insert the";
    char* into_drive = "into drive";
    char* press_enter = "and press ENTER.";
    char label_str[50];
    
    clear_screen();
    draw_main_content_area();
    
    snprintf(message, sizeof(message), "%s %c %s '%s' %s", 
             insert_disk, disk, into_drive, get_disk_label(disk), press_enter);
    
    draw_box(x, y, width, height);
    
    put_string_at(x + 2, y + 2, message, (LIGHTGRAY << 4) | BLACK);
    
    put_string_at(x + 2, y + 4, "Disk label:", (LIGHTGRAY << 4) | BLACK);
    
    snprintf(label_str, sizeof(label_str), "%c: %s", disk, get_disk_label(disk));
    put_string_at(x + 2, y + 5, label_str, (LIGHTGRAY << 4) | BLACK);
    
    while (1) {
        if (kbhit()) {
            int key = getch();
            if (key == 13) return 1;
            if (key == 27) {
                if (display_exit_confirmation()) {
                    return 0;
                }
            }
            if (key == 0) {
                key = getch();
                if (key == 0x3B) {
                    display_help_screens("disk");
                } else if (key == 0x3D) {
                    if (display_exit_confirmation()) {
                        return 0;
                    }
                }
            }
        }
        delay(50);
    }
}
