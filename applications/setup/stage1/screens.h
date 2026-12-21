#ifndef SCREENS_H
#define SCREENS_H

void setup_welcome(void);
int setup_type_menu(void);
void setup_directory_menu(char *directory);
void display_configuration_confirmation(const char* windows_dir, const char* setup_type);
void display_completion_screen(void);
void setup_loading_screen(void);
const char *sysinfo_get_display_key(void);
void sysinfo_get_confirmed_drivers(char *display_drv, int display_size,
                                   char *mouse_drv, int mouse_size);
int prompt_for_disk_path(char disk_char, char *alt_path, int alt_size);

#endif
