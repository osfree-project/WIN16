#ifndef SETUPINF_H
#define SETUPINF_H

#if defined(_WINDOWS) || defined(__WINDOWS__)
  #include <windows.h>
#else
  #define FAR            far
  typedef unsigned long  DWORD;
  typedef unsigned int   UINT;
  typedef int            BOOL;
  typedef char FAR       *LPSTR;
  typedef const char FAR *LPCSTR;
  #define CALLBACK        FAR __pascal
#endif

/* ---- базовый доступ к INF ---- */
typedef struct INF_FILE_TAG   FAR *HINF;
typedef struct INF_SECTION_TAG FAR *LPINF_SECTION;
typedef LPINF_SECTION HINF_SECTION;

HINF InfOpen(LPCSTR filename);
void InfClose(HINF hInf);

LPINF_SECTION InfFindSection(HINF hInf, LPCSTR sectionName);
int InfGetLineCount(LPINF_SECTION hSection);
LPCSTR InfGetLine(LPINF_SECTION hSection, int index);

void InfFreeSection(HINF hInf, LPCSTR sectionName);
void InfClearAllCache(HINF hInf);

/* ---- высокоуровневые функции разбора ---- */

typedef struct {
    LPSTR   name;                /* название страны (первое поле в кавычках) */

    /* 10 целочисленных параметров (индексы 0..9) */
    int     ICOUNTRY;            /*  0 Ц международный телефонный код */
    int     ICURRDIGITS;         /*  1 Ц знаков после зап€той в валюте */
    int     ICURRENCY;           /*  2 Ц позици€ символа валюты */
    int     IDATE;               /*  3 Ц формат даты */
    int     IMEASURE;            /*  4 Ц система мер (0=метрическа€) */
    int     INEGCURR;            /*  5 Ц формат отрицательной валюты */
    int     ITIME;               /*  6 Ц 12/24-часовой формат времени */
    int     ITLZERO;             /*  7 Ц ведущий ноль в часах */
    int     ILZERO;              /*  8 Ц ведущий ноль в дн€х/мес€цах */
    int     IDIGITS;             /*  9 Ц количество цифр дробной части */

    /* 10 строковых параметров (индексы 10..19) */
    LPSTR   S1159;               /* 10 Ц строка AM */
    LPSTR   S2359;               /* 11 Ц строка PM */
    LPSTR   SCURRENCY;           /* 12 Ц символ валюты */
    LPSTR   STHOUSAND;           /* 13 Ц разделитель тыс€ч */
    LPSTR   SDECIMAL;            /* 14 Ц дес€тичный разделитель */
    LPSTR   SDATE;               /* 15 Ц разделитель даты */
    LPSTR   STIME;               /* 16 Ц разделитель времени */
    LPSTR   SLIST;               /* 17 Ц разделитель списков */
    LPSTR   SSHORTDATE;          /* 18 Ц краткий формат даты */
    LPSTR   SLONGDATE;           /* 19 Ц полный формат даты */

    LPSTR   lang;                /* 20 Ц трЄхбуквенный код €зыка */
} COUNTRY_ENTRY;

BOOL InfParseCountryLine(LPCSTR line, COUNTRY_ENTRY FAR *entry);
void InfFreeCountryEntry(COUNTRY_ENTRY FAR *entry);

typedef struct {
    LPSTR code;          /* код €зыка (например, "usa") */
    int   disk;          /* номер диска (0, если не указан) */
    LPSTR file;          /* им€ файла без префикса диска, или "" */
    LPSTR description;   /* описание (из кавычек) или NULL */
} LANGUAGE_ENTRY;

BOOL InfParseLanguageLine(LPCSTR line, LANGUAGE_ENTRY FAR *entry);
void InfFreeLanguageEntry(LANGUAGE_ENTRY FAR *entry);

typedef struct {
    LPSTR code;          /* код раскладки (например, "beldll") */
    int   disk;          /* номер диска (0, если нет префикса) */
    LPSTR file;          /* им€ файла DLL или "" */
    LPSTR description;   /* описание (из кавычек) или NULL */
} KEYBOARD_ENTRY;

BOOL InfParseKeyboardLine(LPCSTR line, KEYBOARD_ENTRY FAR *entry);
void InfFreeKeyboardEntry(KEYBOARD_ENTRY FAR *entry);

/*!
 * @brief Parsed contents of the SETUP.INF [data] section.
 *
 * Numeric fields are zero when the corresponding key is absent. String
 * fields are NULL when absent and are allocated in far memory; release
 * them with InfFreeDataEntry(). The @c defdir field keeps its drive-letter
 * colon and must never be passed to remove_disk_prefix().
 */
typedef struct {
    /*! @brief Minimum free space for a 386 installation, in bytes. */
    long  neededspace386;
    /*! @brief Minimum free space for a 286 installation, in bytes. */
    long  neededspace286;
    /*! @brief Minimum free space for a network installation, in bytes. */
    long  neededspace_net;
    /*! @brief Default translation table (code page) when DOS reports none. */
    int   defxlat;
    /*! @brief Source disk number for @c logodata_2x_file, or 0 when absent. */
    int   logodata_2x_disk;
    /*! @brief Startup program name, used to launch Stage 2 (e.g. "WIN.COM"). */
    LPSTR startup;
    /*! @brief Default installation directory including drive letter. */
    LPSTR defdir;
    /*! @brief Short product name for screen messages. */
    LPSTR shortname;
    /*! @brief Long product name including version, for the welcome screen. */
    LPSTR welcome;
    /*! @brief Default language code; a key into the [language] section. */
    LPSTR deflang;
    /*! @brief Default keyboard DLL key; a key into [keyboard.tables]. */
    LPSTR defkeydll;
    /*! @brief Program invoked after setup completes. */
    LPSTR exec;
    /*! @brief Command-line arguments passed to @c exec. */
    LPSTR execcmd;
    /*! @brief Logo data file used when a 2.x display driver is installed. */
    LPSTR logodata_2x_file;
    /*! @brief Command line used to open the online documentation. */
    LPSTR readme;
} DATA_ENTRY;

/*!
 * @brief Applies one [data] line to an accumulating DATA_ENTRY.
 *
 * Recognises the fourteen documented [data] keys and stores the value in
 * the matching field. Leading whitespace is skipped before the comment
 * test, so indented comment lines are rejected. Lines without '=' are
 * rejected, which also discards orphan comment-continuation lines.
 * Values may be bare or double-quoted; only @c logodata_2x_file has its
 * disk prefix separated, all other values are stored verbatim.
 *
 * @param[in]     line  Raw line from the [data] section. Not modified.
 * @param[in,out] entry Structure to update. Must be zeroed by the caller
 *                      before the first call; the parser does not reset it.
 * @return TRUE when a known key was applied, FALSE otherwise.
 * @retval FALSE The line is empty, a comment, has no '=', carries an
 *               unknown key, or a far-memory allocation failed.
 * @note Unlike InfParseLanguageLine and InfParseKeyboardLine, this parser
 *       accumulates across calls and never clears @p entry. A repeated key
 *       overwrites the previous value and releases its far memory.
 */
BOOL InfParseDataLine(LPCSTR line, DATA_ENTRY FAR *entry);

/*!
 * @brief Releases every far string in a DATA_ENTRY and zeroes the structure.
 *
 * @param[in,out] entry Structure to release; may be NULL or already zeroed.
 */
void InfFreeDataEntry(DATA_ENTRY FAR *entry);

/*!
 * @brief Parsed contents of one [machine] section entry.
 *
 * A machine entry spans several INF lines: a header line of the form
 * "description", "machine_id" followed by positional continuation lines
 * (system_drv, kbd_drv, kbd_type, mouse_drv, disp_drv, sound_drv,
 * comm_drv, himem_switch, ebios) and up to ten cookie strings. All
 * string fields are far-allocated; release them with
 * InfFreeMachineEntry().
 */
typedef struct {
    LPSTR description;   /* human-readable machine description */
    LPSTR machine_id;    /* numeric ID quoted on the header line */
    LPSTR system_drv;    /* field 0; bare "system" normalised to "system.drv" */
    LPSTR kbd_drv;       /* field 1 */
    LPSTR kbd_type;      /* field 2; key into [keyboard.types] */
    LPSTR mouse_drv;     /* field 3 */
    LPSTR disp_drv;      /* field 4; key into [display] */
    LPSTR sound_drv;     /* field 5 */
    LPSTR comm_drv;      /* field 6 */
    LPSTR himem_switch;  /* field 7 */
    LPSTR ebios;         /* field 8 */
    LPSTR cookies[10];   /* fields 9 and beyond, capped at ten */
    int   cookie_count;  /* number of valid entries in @c cookies */
} MACHINE_ENTRY;

/*!
 * @brief Parses one [machine] entry beginning at @p start_index.
 *
 * Consumes the header line and all continuation lines up to (but not
 * including) the next header line. Comment and empty lines are skipped;
 * inline comments on continuation lines are stripped; surrounding
 * quotes are removed from values. Continuation values are assigned
 * strictly positionally. The literal value "system" in field 0 is
 * normalised to "system.drv".
 *
 * @param[in]  hSection    Handle to the [machine] INF section.
 * @param[in]  start_index Index of the first line to examine.
 * @param[out] next_index  Receives the index of the next entry, or the
 *                         section line count when none follows. Always
 *                         greater than @p start_index on TRUE.
 * @param[out] entry       Structure to populate; must be zeroed by the
 *                         caller. Release with InfFreeMachineEntry().
 * @return TRUE when a header line was found and parsed.
 * @retval TRUE  An entry was stored into @p entry.
 * @retval FALSE No header line exists at or after @p start_index, or a
 *               required allocation failed; @p entry is left zeroed.
 */
BOOL InfParseMachineEntry(LPINF_SECTION hSection, int start_index,
                          int *next_index, MACHINE_ENTRY FAR *entry);

/*!
 * @brief Releases every far string in a MACHINE_ENTRY and zeroes it.
 *
 * @param[in,out] entry Structure to release; may be NULL or already zeroed.
 */
void InfFreeMachineEntry(MACHINE_ENTRY FAR *entry);

#endif
