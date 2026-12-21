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
 @brief Detects the installed CPU family via FLAGS bit tests.
 Test 1 reads bits 12-15 of FLAGS: on 8086/8088 they are hardwired
 to 1, on 286 and above they read as 0. Test 2 tries to set the IOPL
 bits (12-13) via POPF: on 286 in real mode POPF cannot modify IOPL,
 on 386 and above it can, so a stuck IOPL identifies a 286 while a
 writable IOPL identifies 386 or better. Only 16-bit instructions are
 used, so no invalid-opcode exception can occur on any supported CPU.
 @return Detected CPU family code.
 @retval 0 CPU_8086 (8086/8088).
 @retval 1 CPU_286.
 @retval 2 CPU_386 or better.
*/
int detect_cpu_type(void) {
    unsigned short flags_mask;
    unsigned short iopl_result;

    /* Test 1: 8086 vs 286+ via FLAGS bits 12-15 */
    _asm {
        pushf
        pop ax
        mov flags_mask, ax
        and flags_mask, 0F000h
    }
    if (flags_mask == 0xF000) {
        log_message("CPU detected: 8086");
        return 0; /* CPU_8086 */
    }

    /* Test 2: 286 vs 386+ via IOPL stick test, 16-bit only */
    _asm {
        pushf
        pop ax
        mov bx, ax          ; save original FLAGS
        or  ax, 3000h       ; request IOPL = 3
        push ax
        popf
        pushf
        pop ax
        mov iopl_result, ax
        push bx
        popf                ; restore original FLAGS
        and iopl_result, 3000h
    }
    if (iopl_result != 0) {
        log_message("CPU detected: 386");
        return 2; /* CPU_386 */
    }
    log_message("CPU detected: 286");
    return 1; /* CPU_286 */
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

/*!
 * @brief Detects the machine type via BIOS calls and ROM signatures.
 *
 * Uses INT 15h/AH=C0h via int86x() to get the ROM Configuration Table
 * into a SREGS structure, then checks OEM-specific signatures documented
 * in Ralf Brown's Interrupt List Release 61 (16jul00).
 *
 * @return String ID ("1".."13") matching [machine] section entries.
 *         Returns specific OEM IDs when detected, "1" as fallback.
 */
const char* detect_machine_id(void) {
    union REGS r;
    struct SREGS sregs;
    unsigned char far *rom_table;
    unsigned table_seg, table_ofs;
    unsigned table_len;
    unsigned char model, submodel, revision;
    unsigned char far *sig;
    unsigned char far *ptr;

    log_message("detect_machine_id: Starting machine detection");

    /* Check HP Vectra first: INT 16h, AX=6F00h, BX=4850h ("HP") */
    r.x.ax = 0x6F00;
    r.x.bx = 0;
    r.x.cflag = 0;
    int86(0x16, &r, &r);
    if (!(r.x.cflag & 1) && r.x.bx == 0x4850) {
        log_message("detect_machine_id: HP Vectra detected -> ID 2");
        return "2";
    }

    /* Check HP 95LX: INT 15h, AX=4DD4h, BX=4850h ("HP") */
    r.x.ax = 0x4DD4;
    r.x.bx = 0;
    int86(0x15, &r, &r);
    if (r.x.bx == 0x4850) {
        log_message("detect_machine_id: HP 95LX detected -> ID 2");
        return "2";
    }

    /* Try INT 15h, AH=C0h (AT and above) to get ROM Configuration Table.
     * This call returns ES:BX pointing to the table, so we must use
     * int86x() which populates the SREGS structure with ES. */
    r.h.ah = 0xC0;
    r.x.cflag = 0;
    sregs.es = 0;
    int86x(0x15, &r, &r, &sregs);

    if (!(r.x.cflag & 1) && r.h.ah == 0) {
        /* AT-compatible: ROM Configuration Table available via ES:BX */
        table_seg = sregs.es;
        table_ofs = r.x.bx;
        rom_table = (unsigned char far *)MK_FP(table_seg, table_ofs);

        /* Read table length from first word */
        table_len = *((unsigned far *)rom_table);

        /* Read model, submodel, revision */
        model = rom_table[2];
        submodel = rom_table[3];
        revision = rom_table[4];

        log_message("detect_machine_id: INT 15h/C0h succeeded, model=0x%02X, submodel=0x%02X, rev=0x%02X",
                    model, submodel, revision);

        /* AST: model=FCh, submodel=01h, revision=20h (06/10/92) */
        if (model == 0xFC && submodel == 0x01 && revision == 0x20) {
            log_message("detect_machine_id: AST Premium 386/486 detected -> ID 10");
            return "10";
        }

        /* Also check AST via signature after table */
        sig = (unsigned char far *)MK_FP(table_seg, table_ofs + table_len + 1);
        if (sig[0] == 'C' && sig[1] == 'O' && sig[2] == 'P' && sig[3] == 'Y' &&
            sig[4] == 'R' && sig[5] == 'I' && sig[6] == 'G' && sig[7] == 'H' &&
            sig[8] == 'T' && sig[9] == ' ' && sig[10] == 'A' && sig[11] == 'S' &&
            sig[12] == 'T' && sig[13] == ' ' && sig[14] == 'R' && sig[15] == 'E' &&
            sig[16] == 'S' && sig[17] == 'E' && sig[18] == 'A' && sig[19] == 'R' &&
            sig[20] == 'C' && sig[21] == 'H') {
            log_message("detect_machine_id: AST detected via signature -> ID 10");
            return "10";
        }

        /* Zenith 386: model=FCh, submodel=94h */
        if (model == 0xFC && submodel == 0x94) {
            log_message("detect_machine_id: Zenith 386 detected -> ID 6");
            return "6";
        }

        /* Check Toshiba: "TOSHIBA" at F000:E010 */
        sig = (unsigned char far *)MK_FP(0xF000, 0xE010);
        if (sig[0] == 'T' && sig[1] == 'O' && sig[2] == 'S' && sig[3] == 'H' &&
            sig[4] == 'I' && sig[5] == 'B' && sig[6] == 'A') {
            /* Toshiba detected. Distinguish by submodel:
             * T1600: model=FCh, submodel=2Bh -> ID 12
             * T5200: model=FCh, submodel=26h -> ID 13
             */
            if (model == 0xFC && submodel == 0x2B) {
                log_message("detect_machine_id: Toshiba T1600 detected -> ID 12");
                return "12";
            }
            if (model == 0xFC && submodel == 0x26) {
                log_message("detect_machine_id: Toshiba T5200 detected -> ID 13");
                return "13";
            }
            /* Unknown Toshiba model, default to T1600 */
            log_message("detect_machine_id: Toshiba (unknown model=0x%02X, submodel=0x%02X) -> ID 12",
                        model, submodel);
            return "12";
        }

        /* Generic AT-compatible machine */
        log_message("detect_machine_id: Generic AT-compatible -> ID 1");
        return "1";
    }

    /* Fallback: read model byte at FFFF:000E (PC/XT) using far pointer */
    ptr = (unsigned char far *)MK_FP(0xFFFF, 0x000E);
    {
        unsigned char model_byte = *ptr;
        log_message("detect_machine_id: Fallback model byte = 0x%02X", model_byte);
    }

    log_message("detect_machine_id: PC/XT compatible -> ID 1");
    return "1";
}

/*!
 * @brief Detects the active display adapter and maps it to an INF key.
 *
 * Tries the VGA-and-later combination-code service (INT 10h, AH=1Ah)
 * first, then the EGA information service (INT 10h, AH=12h, BL=10h),
 * and finally falls back to the BIOS equipment word (INT 11h) for CGA.
 * Monochrome MDA and unknown adapters yield NULL so the caller keeps
 * the INF-derived default.
 *
 * @return Near pointer to a static [display] key string: "vga",
 *         "vgamono", "mcga", "egahires", "egamono" or "cga".
 * @retval NULL No confident answer (MDA, Hercules or absent service).
 */
const char *detect_display_id(void)
{
    union REGS regs;
    unsigned int equip;
    unsigned int mode;

    /* VGA and later: INT 10h AH=1Ah returns AL=1Ah when supported */
    regs.x.ax = 0x1A00;
    int86(0x10, &regs, &regs);
    if (regs.h.al == 0x1A) {
        switch (regs.h.bl) {
            case 0x08:
                return "vga";
            case 0x07:
                return "vgamono";
            case 0x0C:
            case 0x0B:
                return "mcga";
            case 0x04:
                return "egahires";
            case 0x05:
                return "egamono";
            case 0x02:
                return "cga";
            default:
                return NULL;
        }
    }

    /* EGA: INT 10h AH=12h BL=10h leaves BL in 0..3 only when present */
    regs.x.ax = 0x1200;
    regs.h.bl = 0x10;
    int86(0x10, &regs, &regs);
    if (regs.h.bl <= 3) {
        return (regs.h.bh == 1) ? "egamono" : "egahires";
    }

    /* CGA or MDA from the BIOS equipment word */
    int86(0x11, &regs, &regs);
    equip = regs.x.ax;
    mode = (equip >> 4) & 3;
    if (mode == 1 || mode == 2) {
        return "cga";
    }
    return NULL;
}

/*!
 * @brief Detects a pointing device through the mouse driver interface.
 *
 * Calls INT 33h AX=0000h; a present driver returns AX=0FFFFh and the
 * button count in BX. The detected device is reported with the generic
 * Microsoft/PS/2 key, absence with the nomouse key.
 *
 * @return Near pointer to a static [pointing.device] key string:
 *         "ps2mouse" when a driver answered INT 33h, "nomouse" when
 *         no mouse driver is installed.
 */
const char *detect_mouse_id(void)
{
    union REGS regs;

    regs.x.ax = 0x0000;
    int86(0x33, &regs, &regs);
    if (regs.x.ax == 0xFFFF) {
        return "ps2mouse";
    }
    return "nomouse";
}
