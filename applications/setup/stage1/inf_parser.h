#ifndef INF_PARSER_H
#define INF_PARSER_H

#include "machine_list.h"
#include "setup_core.h"

/* Machine list operations */
void machine_list_init(void);
void machine_list_add(const MachineEntry *entry);
MachineEntry* machine_list_get(int index);
int machine_list_count(void);
void machine_list_clear(void);
void machine_list_free(void);

/* INF parsing functions */
void preparse_inf_file();
void parse_inf_file();
void parse_machine_section(void);
void parse_mouse_section(void);
void parse_kbdtype_section(void);
void parse_language_section(void);
void parse_network_section(void);
void parse_data_section(void);
void apply_data_defaults(void);
/*!
@brief Parses the [disks] section into the global disk list.
*/
void parse_disks_section(void);

/*!
@brief Parses the [display] section into the global display list.
*/
void parse_display_section(void);

/*!
@brief Parses the [keyboard.tables] section into the global table list.
*/
void parse_kbdlay_section(void);

#endif
