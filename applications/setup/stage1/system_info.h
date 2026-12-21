#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

int detect_cpu_type(void);
long detect_memory(void);
const char* detect_machine_id(void);

/*!
 * @brief Returns the INF [display] key of the detected adapter.
 *
 * @return Near pointer to a static key string.
 * @retval NULL The adapter could not be identified with confidence.
 */
const char *detect_display_id(void);

/*!
 * @brief Returns the INF [pointing.device] key of the detected mouse.
 *
 * @return Near pointer to a static key string ("ps2mouse" or "nomouse").
 */
const char *detect_mouse_id(void);

#endif
