/*!
 * @file system_info.c
 * @brief CPU type and extended memory detection via inline assembly.
 *
 * Provides hardware identification used by Setup to select the
 * appropriate file lists and disk-space thresholds.
 */

#include <dos.h>
#include "system_info.h"
#include "log.h"

/*!
 * @brief Detects the installed CPU family via flag-toggle tests.
 *
 * Toggles bit 14 of FLAGS to distinguish 8086 from 286-or-better,
 * then runs a second flag test to separate 286 from 386. Logs the
 * detected family.
 *
 * @return Detected CPU family code.
 * @retval 0 CPU_8086 (8086/8088).
 * @retval 1 CPU_286.
 * @retval 2 CPU_386 or better.
 *
 * @note The 286/386 separation toggles bit 14 (0x4000) rather than the
 *       EFLAGS alignment-check bit 18; on real hardware this may not
 *       distinguish 286 from 386 as the in-code comment implies.
 */
int detect_cpu_type() {
    unsigned short flags1, flags2;
    
    _asm {
        pushf
        pop ax
        mov flags1, ax
        xor ax, 0x4000
        push ax
        popf
        pushf
        pop ax
        mov flags2, ax
        push flags1
        popf
    }
    
    if ((flags1 ^ flags2) & 0x4000) {
        /* 286 or better detected */
        unsigned int result;
        
        _asm {
            ; Try to toggle AC bit in EFLAGS (bit 18) - only works on 386+
            pushf
            pushf
            pop ax
            mov bx, ax
            xor ax, 4000h   ; Try to change bit 18 (AC flag)
            push ax
            popf
            pushf
            pop ax
            popf
            cmp ax, bx
            je not_386
            mov result, 2   ; 386 detected
            jmp done
        not_386:
            mov result, 1   ; 286 detected  
        done:
        }
        
        if (result == 2) {
            log_message("CPU detected: 386");
            return 2; /* CPU_386 */
        } else {
            log_message("CPU detected: 286");
            return 1; /* CPU_286 */
        }
    }
    
    log_message("CPU detected: 8086");
    return 0; /* CPU_8086 */
}

/*!
 * @brief Returns the size of extended memory in bytes.
 *
 * Reads the extended-memory size via BIOS INT 15h function 88h
 * (kilobytes above 1 MB) and converts the result to bytes.
 *
 * @return Extended memory size in bytes, or 0 when the BIOS reports none.
 */
long detect_memory() {
    unsigned short extended_memory = 0;
    _asm {
        mov ah, 0x88
        int 0x15
        mov extended_memory, ax
    }
    return (long)extended_memory * 1024L;
}
