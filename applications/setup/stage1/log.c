/*!
 * @file log.c
 * @brief Unbuffered diagnostic logging to a single setup log file.
 *
 * Provides a module-global log stream used by all setup components.
 * Messages are written immediately (buffering disabled, explicit flush)
 * so the log survives a crash or an early exit. All logging calls are
 * silent no-ops until log_init() successfully opens the file.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "log.h"
#include "setup_core.h"

/*!
 * @brief Handle of the currently open log file, or NULL when logging is inactive.
 *
 * Owned by this module; opened by log_init(), closed by log_close()
 * or by a repeated log_init() call.
 */
static FILE *log_handle = NULL;

/*!
 * @brief Opens the log file, replacing any previously opened one.
 *
 * Closes the current log stream if active, then opens @p filename in
 * write mode ("w"), truncating an existing file. Buffering is disabled
 * with setbuf() so every message reaches the disk immediately.
 *
 * @param[in] filename Path of the log file to create or overwrite.
 *
 * @note On fopen() failure the handle stays NULL and all subsequent
 *       log_message() calls are silently discarded; no error is reported.
 */
void log_init()
{
    if (log_handle) {
        fclose(log_handle);
    }
    
    log_handle = fopen(g_config.logFile, "w");
    if (log_handle) {
        setbuf(log_handle, NULL);
    }
}

/*!
 * @brief Appends one formatted message line to the log.
 *
 * Formats the message with vfprintf(), appends a newline and flushes
 * the stream. Does nothing when the log is not open (before log_init()
 * or after log_close()).
 *
 * @param[in] format printf-style format string.
 * @param[in] ...    Arguments matching @p format.
 */
void log_message(const char* format, ...)
{
    if (log_handle) {
        va_list args;
        va_start(args, format);
        vfprintf(log_handle, format, args);
        fprintf(log_handle, "\n");
        fflush(log_handle);
        va_end(args);
    }
}

/*!
 * @brief Closes the log file and marks logging as inactive.
 *
 * Safe to call when no log is open; in that case it does nothing.
 */
void log_close(void)
{
    if (log_handle) {
        fclose(log_handle);
        log_handle = NULL;
    }
}

/*!
 * @brief Returns the current log stream handle.
 *
 * @return Active log stream, or NULL when logging is inactive.
 * @retval NULL     No log file is currently open.
 * @retval non-NULL Handle of the open log stream; owned by this module,
 *                  must not be closed by the caller.
 */
FILE* get_log_handle(void)
{
    return log_handle;
}
