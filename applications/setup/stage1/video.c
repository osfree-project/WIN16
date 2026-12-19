/*!
 * @file video.c
 * @brief Low-level video output for the 80x25 text-mode display.
 *
 * Provides direct VRAM manipulation at 0xB8000000, BIOS-based video
 * mode and cursor control, and full-screen / rectangular-area
 * save/restore facilities used by the Setup UI.
 */
#include <dos.h>
#include "video.h"

/*!
 * @brief Pointer to the color text-mode video memory (0xB8000000).
 *
 * Each cell is a ScreenChar (character + attribute byte). Hardcoded
 * to the CGA/EGA/VGA color adapter address.
 */
static struct ScreenChar far *video_memory = (struct ScreenChar far *)0xB8000000L;

/*!
 * @brief Backup copy of the entire screen content.
 *
 * Filled by save_screen_state() and restored by restore_screen_state().
 * Holds one ScreenChar per screen cell (80x25).
 */
static struct ScreenChar screen_buffer[SCREEN_HEIGHT][SCREEN_WIDTH];

/*!
 * @brief Flag indicating whether screen_buffer currently holds valid data.
 *
 * Set to 1 by save_screen_state(), reset to 0 by restore_screen_state().
 */
static int screen_saved = 0;

/*!
 * @brief Sets the video mode via BIOS INT 10h, function 00h.
 *
 * @param[in] mode Video mode number (e.g. 3 for 80x25 text).
 */
void set_video_mode(int mode) {
    union REGS regs;
    regs.h.ah = 0x00;
    regs.h.al = mode;
    int86(0x10, &regs, &regs);
}

/*!
 * @brief Positions the hardware cursor via BIOS INT 10h, function 02h.
 *
 * @param[in] x Column (0-based).
 * @param[in] y Row (0-based).
 */
void set_cursor_pos(int x, int y) {
    union REGS regs;
    regs.h.ah = 0x02;
    regs.h.dh = y;
    regs.h.dl = x;
    regs.h.bh = 0;
    int86(0x10, &regs, &regs);
}

/*!
 @brief Switches the VGA attribute bit 7 from blink to background intensity.
 After this call, colours with bit 7 set (e.g. WHITE<<4) render as
 bright backgrounds instead of blinking. Called once from init_ui().
*/
void enable_bright_background(void) {
    union REGS regs;
    regs.x.ax = 0x1003;
    regs.x.bx = 0x0000;
    int86(0x10, &regs, &regs);
}

/*!
 * @brief Returns the current cursor column via BIOS INT 10h, function 03h.
 *
 * @return Cursor column (0-based).
 */
int get_cursor_x(void) {
    union REGS regs;
    regs.h.ah = 0x03;
    regs.h.bh = 0;
    int86(0x10, &regs, &regs);
    return regs.h.dl;
}

/*!
 * @brief Returns the current cursor row via BIOS INT 10h, function 03h.
 *
 * @return Cursor row (0-based).
 */
int get_cursor_y(void) {
    union REGS regs;
    regs.h.ah = 0x03;
    regs.h.bh = 0;
    int86(0x10, &regs, &regs);
    return regs.h.dh;
}

/*!
 * @brief Hides the hardware cursor by setting scan lines 0x20-0x00
 *        via BIOS INT 10h, function 01h.
 */
void hide_cursor(void) {
    set_cursor_shape(0x20, 0x00);
}


/*!
 * @brief Shows the hardware cursor with scan lines 0x06-0x07
 *        via BIOS INT 10h, function 01h.
 */
void show_cursor(void) {
    set_cursor_shape(6, 7);
}

/*!
 @brief Sets the hardware cursor shape via BIOS INT 10h, function 01h.
 Single place for all cursor-scanline programming; UI modules must use
 this function or the two wrappers below instead of calling INT 10h.
 @param[in] start_scan First cursor scan line (0x00..0x0F), or 0x20 to hide.
 @param[in] end_scan   Last cursor scan line (0x00..0x0F).
*/
void set_cursor_shape(int start_scan, int end_scan) {
    union REGS regs;
    regs.h.ah = 0x01;
    regs.h.ch = (unsigned char)start_scan;
    regs.h.cl = (unsigned char)end_scan;
    int86(0x10, &regs, &regs);
}

/*!
 @brief Shows the caret as a two-scanline underline at the cell bottom.
 Used by editable input fields in insert mode.
*/
void show_cursor_underline(void) {
    set_cursor_shape(13, 14);
}

/*!
 @brief Shows the caret as a full-cell block.
 Used by editable input fields in overwrite mode.
*/
void show_cursor_block(void) {
    set_cursor_shape(0, 15);
}

/*!
 * @brief Writes one character with an attribute to VRAM.
 *
 * Coordinates outside the 80x25 screen are silently ignored.
 *
 * @param[in] x Column.
 * @param[in] y Row.
 * @param[in] c Character to write.
 * @param[in] color Attribute byte (foreground/background color pair).
 */
void put_char_at(int x, int y, char c, int color) {
    int offset;
    
    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT) {
        return;
    }
    
    offset = y * SCREEN_WIDTH + x;
    video_memory[offset].character = c;
    video_memory[offset].attribute = color;
}

/*!
 * @brief Writes a null-terminated string starting at (x, y).
 *
 * Characters beyond the right screen edge are dropped.
 *
 * @param[in] x Starting column.
 * @param[in] y Row.
 * @param[in] str String to write.
 * @param[in] color Attribute byte.
 */
void put_string_at(int x, int y, const char *str, int color) {
    struct ScreenChar far *p;
    int i;
    if (y < 0 || y >= SCREEN_HEIGHT || x < 0 || x >= SCREEN_WIDTH) return;
    p = video_memory + y * SCREEN_WIDTH + x;
    for (i = 0; str[i] != '\0' && (x + i) < SCREEN_WIDTH; i++) {
        p[i].character = str[i];
        p[i].attribute = (unsigned char)color;
    }
}

/*!
 * @brief Copies the entire screen content into screen_buffer.
 *
 * Sets the screen_saved flag so restore_screen_state() can later
 * bring the screen back to this state.
 */
void save_screen_state(void) {
    int i, j;
    for (i = 0; i < SCREEN_HEIGHT; i++) {
        for (j = 0; j < SCREEN_WIDTH; j++) {
            int offset = i * SCREEN_WIDTH + j;
            screen_buffer[i][j].character = video_memory[offset].character;
            screen_buffer[i][j].attribute = video_memory[offset].attribute;
        }
    }
    screen_saved = 1;
}

/*!
 * @brief Restores the screen from screen_buffer.
 *
 * Does nothing if save_screen_state() has not been called
 * (screen_saved is 0).
 */
void restore_screen_state(void) {
    int i, j;
    if (!screen_saved) return;
    
    for (i = 0; i < SCREEN_HEIGHT; i++) {
        for (j = 0; j < SCREEN_WIDTH; j++) {
            int offset = i * SCREEN_WIDTH + j;
            video_memory[offset].character = screen_buffer[i][j].character;
            video_memory[offset].attribute = screen_buffer[i][j].attribute;
        }
    }
    screen_saved = 0;
}

/*!
 * @brief Clears the screen by filling every cell with a space.
 *
 * Uses the standard Setup background color (blue background,
 * light-gray foreground) and resets the cursor to (0, 0).
 */
void clear_screen_direct(void) {
    _asm {
        push es
        push di
        mov ax, 0B800h
        mov es, ax
        xor di, di
        mov ax, 1720h       /* ' ' (0x20) | ((BLUE<<4)|LIGHTGRAY = 0x17) << 8 */
        mov cx, 2000        /* 80 * 25 */
        rep stosw
        pop di
        pop es
    }
    set_cursor_pos(0, 0);
}

/* New function to save a rectangular screen area */
void save_screen_area(int x, int y, int width, int height, struct ScreenChar far *buffer) {
    int i, j;
    int offset;
    
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + width > SCREEN_WIDTH) width = SCREEN_WIDTH - x;
    if (y + height > SCREEN_HEIGHT) height = SCREEN_HEIGHT - y;
    
    for (i = 0; i < height; i++) {
        for (j = 0; j < width; j++) {
            offset = (y + i) * SCREEN_WIDTH + (x + j);
            buffer[i * width + j] = video_memory[offset];
        }
    }
}

/* New function to restore a rectangular screen area */
void restore_screen_area(int x, int y, int width, int height, struct ScreenChar far *buffer) {
    int i, j;
    int offset;
    
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + width > SCREEN_WIDTH) width = SCREEN_WIDTH - x;
    if (y + height > SCREEN_HEIGHT) height = SCREEN_HEIGHT - y;
    
    for (i = 0; i < height; i++) {
        for (j = 0; j < width; j++) {
            offset = (y + i) * SCREEN_WIDTH + (x + j);
            video_memory[offset] = buffer[i * width + j];
        }
    }
}
