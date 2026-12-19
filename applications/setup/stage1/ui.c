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
#include <dos.h>
#include <i86.h>

/*!
 * @brief Custom 8x16 font data for the welcome-screen logo.
 *
 * Eight glyphs in row-major cell order (row 0 cols 0..3, row 1 cols 0..3).
 * Each glyph is 16 bytes, one per row; MSB is the leftmost pixel.
 * The four centre glyphs (1, 2, 5, 6) have the central yellow square
 * OR-ed into their lower/upper rows, since it is black in the source
 * BMP mask and must be rendered via the foreground colour of their
 * attributes.
 */
static const unsigned char logo_font_data[8 * 16] = {
    /* cell (row 0, col 0) - red quadrant, white dither dots */
    0xAA, 0xD4, 0x61, 0x98, 0xE6, 0x50, 0xA9, 0xD4,
    0x62, 0x98, 0xE5, 0x50, 0xAA, 0xD4, 0x61, 0x98,
    /* cell (row 0, col 1) - red quadrant + yellow square (right half) */
    0xA0, 0x08, 0x40, 0x10, 0x00, 0x80, 0x20, 0x48,
    0x00, 0x10, 0x80, 0x00, 0x6F, 0x0F, 0x0F, 0x8F,
    /* cell (row 0, col 2) - green quadrant + yellow square (left half) */
    0xB6, 0x6D, 0x55, 0xAA, 0x92, 0x24, 0x11, 0x44,
    0x84, 0x10, 0x10, 0x02, 0xF0, 0xF0, 0xF0, 0xF0,
    /* cell (row 0, col 3) - green quadrant, white dither dots */
    0xDB, 0xB6, 0x55, 0xAA, 0x49, 0x92, 0x11, 0x44,
    0x21, 0x84, 0x41, 0x08, 0x82, 0x00, 0x00, 0x00,
    /* cell (row 1, col 0) - magenta quadrant, white dither dots */
    0x00, 0x00, 0x00, 0x41, 0x10, 0x82, 0x21, 0x84,
    0x22, 0x88, 0x49, 0x92, 0x55, 0xAA, 0x6D, 0xDB,
    /* cell (row 1, col 1) - magenta quadrant + yellow square (right half) */
    0x0F, 0x0F, 0x0F, 0x0F, 0x40, 0x08, 0x08, 0x21,
    0x22, 0x88, 0x24, 0x49, 0x55, 0xAA, 0xB6, 0x6D,
    /* cell (row 1, col 2) - blue quadrant + yellow square (left half) */
    0xF1, 0xF0, 0xF0, 0xF6, 0x00, 0x01, 0x08, 0x00,
    0x12, 0x04, 0x01, 0x00, 0x08, 0x02, 0x10, 0x05,
    /* cell (row 1, col 3) - blue quadrant, white dither dots */
    0x19, 0x86, 0x2B, 0x55, 0x0A, 0xA7, 0x19, 0x46,
    0x2B, 0x95, 0x0A, 0x67, 0x19, 0x86, 0x2B, 0x55
};

/*!
 * @brief Loads a custom 8x16 font into VGA text mode via INT 10h, AH=11h.
 *
 * Open Watcom's WORDREGS has no bp member and int86x() cannot pass BP,
 * so ES:BP is loaded directly in inline assembly; ES and BP are saved
 * and restored around the call.
 *
 * @param [in] font_data  Far pointer to the font glyph data. Not modified.
 * @param [in] num_glyphs Number of glyphs to load.
 */
void load_logo_font(const unsigned char far *font_data, int num_glyphs)
{
    unsigned int font_seg = FP_SEG(font_data);
    unsigned int font_ofs = FP_OFF(font_data);
    _asm {
        push es
        push bp
        mov ax, 1100h
        mov bx, 1000h        ; BH=16 bytes per glyph (8x16), BL=font block 0
        mov cx, num_glyphs
        mov dx, 00C0h
        mov es, font_seg
        mov bp, font_ofs
        int 10h
        pop bp
        pop es
    }
}

/*!
 * @brief Attribute bytes for the eight logo cells.
 *
 * Each byte is (background << 4) | foreground. The four corner cells
 * use fg=15 (white dither dots) on the quadrant-coloured background;
 * the four centre cells use fg=14 (yellow centre) on the quadrant
 * background. Indexed [row * 4 + col].
 */
static const unsigned char logo_font_attrs[2 * 4] = {
    0x4F, 0x4F, 0x2F, 0x2F,   /* row 0: red,   red,   green, green  */
    0x5F, 0x5F, 0x1F, 0x1F    /* row 1: magenta, magenta, blue, blue */
};


/*!
 * @brief Draws the 32x32 logo at the specified text coordinates.
 *
 * Glyph indices are taken from a fixed row-major table that matches
 * logo_font_data; attributes are read from logo_font_attrs so the
 * quadrant colours and the yellow centre are defined in one place.
 *
 * @param [in] col Starting column (0-79).
 * @param [in] row Starting row (0-24).
 */
void draw_logo(int col, int row)
{
    unsigned int far *video_mem = (unsigned int far *)0xB8000000UL;
    int i;
    int j;
    /* Glyph indices: 0=RedDither, 1=GreenDither, 2=MagentaDither,
       3=BlueDither, 4=BottomRight, 5=BottomLeft, 6=TopRight, 7=TopLeft */
    unsigned char glyphs[2][4] = {
        { 0xC0, 0xC1, 0xC2, 0xC3 },
        { 0xC4, 0xC5, 0xC6, 0xC7 }
    };
    for (i = 0; i < 2; ++i) {
        for (j = 0; j < 4; ++j) {
            int offset = (row + i) * 80 + (col + j);
            video_mem[offset] = (unsigned int)glyphs[i][j]
                | ((unsigned int)logo_font_attrs[i * 4 + j] << 8);
        }
    }
}

/*! @brief Initialise the UI: switch to 80x25 text mode (int 10h, ah=00, al=3),
 *  hide the cursor (int 10h, ah=01, ch=0x20) and clear the screen to the
 *  MAIN colour via clear_screen_direct. Called once from setup.c main.
 */
void init_ui(void) {
    set_video_mode(3);
    enable_bright_background();
    hide_cursor();
    load_logo_font(logo_font_data, 8);
    clear_screen_direct();
}

/*! @brief Draw the fixed header band: print "Janus Setup" at (1, 1) and a
 *  horizontal box-drawing line (0xCD repeated) on row 2, both in the
 *  MAIN_BG/MAIN_FG colour pair. Row 0 is left to display_header.
 */
void draw_standard_header(void) {
    int i, j;
    const char *title = "Janus Setup";

    for (j = 0; j < 4; j++)
    {
      for (i = 0; i < SCREEN_WIDTH; i++) {
          put_char_at(i, j, ' ', (WHITE << 4) | BLACK);
      }
    }
    
    draw_logo(2, 1);
    put_string_at(8, 1, title, (WHITE << 4) | BLACK);
    put_string_at(7, 2, "\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd\xcd", (WHITE << 4) | BLACK);
}

/*!
 * @brief Draw the fixed footer band: clear row SCREEN_HEIGHT-1 with spaces
 * in HEADER_BG/HEADER_FG, print "ENTER=Continue  F1=Help  F3=Exit" at
 * x=2 and the 0xB3 separator at x=50, same colour pair. The keywords
 * ENTER, F1 and F3 are rendered in red on the white background for
 * visual emphasis; the rest of the text is black on white.
 */
void draw_standard_footer(void) {
    int i;
    int x = 2;
    int white_bg = WHITE << 4;
    
    for (i = 0; i < SCREEN_WIDTH; i++) {
        put_char_at(i, SCREEN_HEIGHT - 1, ' ', white_bg | BLACK);
    }
    
    /* "ENTER" in red */
    put_string_at(x, SCREEN_HEIGHT - 1, "ENTER", white_bg | RED);
    x += 5;
    /* "=Continue  " in black */
    put_string_at(x, SCREEN_HEIGHT - 1, "=Continue  ", white_bg | BLACK);
    x += 11;
    /* "F1" in red */
    put_string_at(x, SCREEN_HEIGHT - 1, "F1", white_bg | RED);
    x += 2;
    /* "=Help  " in black */
    put_string_at(x, SCREEN_HEIGHT - 1, "=Help  ", white_bg | BLACK);
    x += 7;
    /* "F3" in red */
    put_string_at(x, SCREEN_HEIGHT - 1, "F3", white_bg | RED);
    x += 2;
    /* "=Exit" in black */
    put_string_at(x, SCREEN_HEIGHT - 1, "=Exit", white_bg | BLACK);
    
    /* Separator at x=50 */
    put_string_at(50, SCREEN_HEIGHT - 1, "\xb3", white_bg | BLACK);
}

/*! @brief Fill the content pane (rows 1 to SCREEN_HEIGHT-2 inclusive) with
 *  space characters in the MAIN colour; header row 0 and footer row are
 *  left untouched. Starts from column 21 to preserve the left stage panel.
 */
void draw_main_content_area(void) {
    int i, j;
    for (i = 5; i < SCREEN_HEIGHT - 1; i++) {
        for (j = 23; j < SCREEN_WIDTH; j++) {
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
    draw_logo(60, 2);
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

/*!
 * @brief Draws the left-side stage indicator panel.
 * Shows all setup stages vertically with the current stage highlighted.
 * Occupies columns 0-19, full screen height.
 *
 * @param [in] current_stage Current stage number (0=Welcome, 1=Hardware,
 *        2=SetupType, 3=Directory, 4=DiskCheck, 5=FileCopy, 6=Config, 7=Complete).
 */
void draw_stage_panel(int current_stage)
{
    int i;
    int row = 5;
    int attr_normal = (BLACK << 4) | LIGHTGRAY;
    int attr_current = (BLACK << 4) | WHITE;
    int attr_done = (BLACK << 4) | GREEN;
    
    /* Stage names */
    const char *stages[] = {
        "Welcome",
        "Setup Type",
        "Configuration",
        "Target Directory",
        "Disk Space Check",
        "File Copy",
        "Complete"
    };
    
    /* Draw panel background (columns 0-20, rows 1 to SCREEN_HEIGHT-2) */
    for (i = 0; i < 22; i++) {
        int y;
        for (y = 4; y < SCREEN_HEIGHT - 1; y++) {
            put_char_at(i, y, ' ', attr_normal);
        }
    }
   
    /* Draw each stage */
    for (i = 0; i < 7; i++) {
        int attr;
        char marker;
        if (i < current_stage) {
            attr = attr_done;
            marker = 251;
        } else if (i == current_stage) {
            attr = attr_current;
            marker = 16;
        } else {
            attr = attr_normal;
            marker = ' ';
        }
        put_char_at(1, row, marker, attr);
        put_string_at(3, row, stages[i], attr);
        row += 2;
    }
}
