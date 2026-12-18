#include <string.h>
#include "rt.h"

extern void I_msvcr100_dll__XcptFilter(CPU *c);
extern void I_msvcr100_dll___crt_debugger_hook(CPU *c);
extern void I_msvcr100_dll___dllonexit(CPU *c);
extern void I_msvcr100_dll___getmainargs(CPU *c);
extern void I_msvcr100_dll___iob_func(CPU *c);
extern void I_msvcr100_dll___set_app_type(CPU *c);
extern void I_msvcr100_dll___setusermatherr(CPU *c);
extern void I_msvcr100_dll__aligned_free(CPU *c);
extern void I_msvcr100_dll__aligned_malloc(CPU *c);
extern void I_msvcr100_dll__amsg_exit(CPU *c);
extern void I_msvcr100_dll__cexit(CPU *c);
extern void I_msvcr100_dll__configthreadlocale(CPU *c);
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__errno(CPU *c);
void I_msvcr100_dll__errno(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__errno(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__exit(CPU *c);
void I_msvcr100_dll__exit(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__exit(c); }
extern void I_api_ms_win_crt_math_l1_1_0_dll__finite(CPU *c);
void I_msvcr100_dll__finite(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll__finite(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll__fseeki64(CPU *c);
void I_msvcr100_dll__fseeki64(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll__fseeki64(c); }
extern void I_api_ms_win_crt_time_l1_1_0_dll__ftime64(CPU *c);
void I_msvcr100_dll__ftime64(CPU *c) { I_api_ms_win_crt_time_l1_1_0_dll__ftime64(c); }
extern void I_api_ms_win_crt_time_l1_1_0_dll__gmtime64_s(CPU *c);
void I_msvcr100_dll__gmtime64_s(CPU *c) { I_api_ms_win_crt_time_l1_1_0_dll__gmtime64_s(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__initterm(CPU *c);
void I_msvcr100_dll__initterm(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__initterm(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__initterm_e(CPU *c);
void I_msvcr100_dll__initterm_e(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__initterm_e(c); }
extern void I_msvcr100_dll__ismbblead(CPU *c);
extern void I_api_ms_win_crt_math_l1_1_0_dll__isnan(CPU *c);
void I_msvcr100_dll__isnan(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll__isnan(c); }
extern void I_msvcr100_dll__lock(CPU *c);
extern void I_msvcr100_dll__onexit(CPU *c);
extern void I_msvcr100_dll__set_abort_behavior(CPU *c);
extern void I_msvcr100_dll__set_invalid_parameter_handler(CPU *c);
extern void I_msvcr100_dll__set_purecall_handler(CPU *c);
extern void I_api_ms_win_crt_string_l1_1_0_dll__strdup(CPU *c);
void I_msvcr100_dll__strdup(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll__strdup(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll__stricmp(CPU *c);
void I_msvcr100_dll__stricmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll__stricmp(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll__strnicmp(CPU *c);
void I_msvcr100_dll__strnicmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll__strnicmp(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll__strtoui64(CPU *c);
void I_msvcr100_dll__strtoui64(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll__strtoui64(c); }
extern void I_api_ms_win_crt_time_l1_1_0_dll__time64(CPU *c);
void I_msvcr100_dll__time64(CPU *c) { I_api_ms_win_crt_time_l1_1_0_dll__time64(c); }
extern void I_msvcr100_dll__unlock(CPU *c);
extern void I_api_ms_win_crt_string_l1_1_0_dll__wcsicmp(CPU *c);
void I_msvcr100_dll__wcsicmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll__wcsicmp(c); }
extern void I_msvcr100_dll__wcsnicmp(CPU *c);
extern void I_api_ms_win_crt_stdio_l1_1_0_dll__wfopen_s(CPU *c);
void I_msvcr100_dll__wfopen_s(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll__wfopen_s(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll__wtof(CPU *c);
void I_msvcr100_dll__wtof(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll__wtof(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll__wtoi(CPU *c);
void I_msvcr100_dll__wtoi(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll__wtoi(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll_abort(CPU *c);
void I_msvcr100_dll_abort(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll_abort(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_atof(CPU *c);
void I_msvcr100_dll_atof(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_atof(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_atoi(CPU *c);
void I_msvcr100_dll_atoi(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_atoi(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_calloc(CPU *c);
void I_msvcr100_dll_calloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_calloc(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll_exit(CPU *c);
void I_msvcr100_dll_exit(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll_exit(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fclose(CPU *c);
void I_msvcr100_dll_fclose(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fclose(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fflush(CPU *c);
void I_msvcr100_dll_fflush(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fflush(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fgets(CPU *c);
void I_msvcr100_dll_fgets(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fgets(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fopen_s(CPU *c);
void I_msvcr100_dll_fopen_s(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fopen_s(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fputs(CPU *c);
void I_msvcr100_dll_fputs(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fputs(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fread(CPU *c);
void I_msvcr100_dll_fread(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fread(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_free(CPU *c);
void I_msvcr100_dll_free(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_free(c); }
extern void I_api_ms_win_crt_math_l1_1_0_dll_frexp(CPU *c);
void I_msvcr100_dll_frexp(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll_frexp(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fseek(CPU *c);
void I_msvcr100_dll_fseek(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fseek(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_ftell(CPU *c);
void I_msvcr100_dll_ftell(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_ftell(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fwrite(CPU *c);
void I_msvcr100_dll_fwrite(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fwrite(c); }
extern void I_api_ms_win_crt_environment_l1_1_0_dll_getenv(CPU *c);
void I_msvcr100_dll_getenv(CPU *c) { I_api_ms_win_crt_environment_l1_1_0_dll_getenv(c); }
extern void I_api_ms_win_crt_math_l1_1_0_dll_ldexp(CPU *c);
void I_msvcr100_dll_ldexp(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll_ldexp(c); }
extern void I_api_ms_win_crt_locale_l1_1_0_dll_localeconv(CPU *c);
void I_msvcr100_dll_localeconv(CPU *c) { I_api_ms_win_crt_locale_l1_1_0_dll_localeconv(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_malloc(CPU *c);
void I_msvcr100_dll_malloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_malloc(c); }
extern void I_api_ms_win_crt_math_l1_1_0_dll_modf(CPU *c);
void I_msvcr100_dll_modf(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll_modf(c); }
extern void I_api_ms_win_crt_utility_l1_1_0_dll_qsort(CPU *c);
void I_msvcr100_dll_qsort(CPU *c) { I_api_ms_win_crt_utility_l1_1_0_dll_qsort(c); }
extern void I_api_ms_win_crt_utility_l1_1_0_dll_rand(CPU *c);
void I_msvcr100_dll_rand(CPU *c) { I_api_ms_win_crt_utility_l1_1_0_dll_rand(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_realloc(CPU *c);
void I_msvcr100_dll_realloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_realloc(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_rewind(CPU *c);
void I_msvcr100_dll_rewind(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_rewind(c); }
extern void I_api_ms_win_crt_utility_l1_1_0_dll_srand(CPU *c);
void I_msvcr100_dll_srand(CPU *c) { I_api_ms_win_crt_utility_l1_1_0_dll_srand(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strcat_s(CPU *c);
void I_msvcr100_dll_strcat_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strcat_s(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strcmp(CPU *c);
void I_msvcr100_dll_strcmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strcmp(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strcpy_s(CPU *c);
void I_msvcr100_dll_strcpy_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strcpy_s(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strcspn(CPU *c);
void I_msvcr100_dll_strcspn(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strcspn(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strlen(CPU *c);
void I_msvcr100_dll_strlen(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strlen(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strncat_s(CPU *c);
void I_msvcr100_dll_strncat_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strncat_s(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strncmp(CPU *c);
void I_msvcr100_dll_strncmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strncmp(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strncpy(CPU *c);
void I_msvcr100_dll_strncpy(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strncpy(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strncpy_s(CPU *c);
void I_msvcr100_dll_strncpy_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strncpy_s(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strspn(CPU *c);
void I_msvcr100_dll_strspn(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strspn(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_strtod(CPU *c);
void I_msvcr100_dll_strtod(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_strtod(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_strtok_s(CPU *c);
void I_msvcr100_dll_strtok_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_strtok_s(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_strtol(CPU *c);
void I_msvcr100_dll_strtol(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_strtol(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_strtoul(CPU *c);
void I_msvcr100_dll_strtoul(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_strtoul(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_tolower(CPU *c);
void I_msvcr100_dll_tolower(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_tolower(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_toupper(CPU *c);
void I_msvcr100_dll_toupper(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_toupper(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_wcscat_s(CPU *c);
void I_msvcr100_dll_wcscat_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_wcscat_s(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_wcschr(CPU *c);
void I_msvcr100_dll_wcschr(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_wcschr(c); }
extern void I_msvcr100_dll_wcscpy_s(CPU *c);
extern void I_api_ms_win_crt_string_l1_1_0_dll_wcsncmp(CPU *c);
void I_msvcr100_dll_wcsncmp(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_wcsncmp(c); }
extern void I_api_ms_win_crt_string_l1_1_0_dll_wcsncpy_s(CPU *c);
void I_msvcr100_dll_wcsncpy_s(CPU *c) { I_api_ms_win_crt_string_l1_1_0_dll_wcsncpy_s(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_wcsrtombs_s(CPU *c);
void I_msvcr100_dll_wcsrtombs_s(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_wcsrtombs_s(c); }

typedef struct { const char *name; gfn fn; } MsvcrEntry;
static const MsvcrEntry g_msvcr_table[] = {
    {"_XcptFilter", I_msvcr100_dll__XcptFilter},
    {"__crt_debugger_hook", I_msvcr100_dll___crt_debugger_hook},
    {"__dllonexit", I_msvcr100_dll___dllonexit},
    {"__getmainargs", I_msvcr100_dll___getmainargs},
    {"__iob_func", I_msvcr100_dll___iob_func},
    {"__set_app_type", I_msvcr100_dll___set_app_type},
    {"__setusermatherr", I_msvcr100_dll___setusermatherr},
    {"_aligned_free", I_msvcr100_dll__aligned_free},
    {"_aligned_malloc", I_msvcr100_dll__aligned_malloc},
    {"_amsg_exit", I_msvcr100_dll__amsg_exit},
    {"_cexit", I_msvcr100_dll__cexit},
    {"_configthreadlocale", I_msvcr100_dll__configthreadlocale},
    {"_errno", I_msvcr100_dll__errno},
    {"_exit", I_msvcr100_dll__exit},
    {"_finite", I_msvcr100_dll__finite},
    {"_fseeki64", I_msvcr100_dll__fseeki64},
    {"_ftime64", I_msvcr100_dll__ftime64},
    {"_gmtime64_s", I_msvcr100_dll__gmtime64_s},
    {"_initterm", I_msvcr100_dll__initterm},
    {"_initterm_e", I_msvcr100_dll__initterm_e},
    {"_ismbblead", I_msvcr100_dll__ismbblead},
    {"_isnan", I_msvcr100_dll__isnan},
    {"_lock", I_msvcr100_dll__lock},
    {"_onexit", I_msvcr100_dll__onexit},
    {"_set_abort_behavior", I_msvcr100_dll__set_abort_behavior},
    {"_set_invalid_parameter_handler", I_msvcr100_dll__set_invalid_parameter_handler},
    {"_set_purecall_handler", I_msvcr100_dll__set_purecall_handler},
    {"_strdup", I_msvcr100_dll__strdup},
    {"_stricmp", I_msvcr100_dll__stricmp},
    {"_strnicmp", I_msvcr100_dll__strnicmp},
    {"_strtoui64", I_msvcr100_dll__strtoui64},
    {"_time64", I_msvcr100_dll__time64},
    {"_unlock", I_msvcr100_dll__unlock},
    {"_wcsicmp", I_msvcr100_dll__wcsicmp},
    {"_wcsnicmp", I_msvcr100_dll__wcsnicmp},
    {"_wfopen_s", I_msvcr100_dll__wfopen_s},
    {"_wtof", I_msvcr100_dll__wtof},
    {"_wtoi", I_msvcr100_dll__wtoi},
    {"abort", I_msvcr100_dll_abort},
    {"atof", I_msvcr100_dll_atof},
    {"atoi", I_msvcr100_dll_atoi},
    {"calloc", I_msvcr100_dll_calloc},
    {"exit", I_msvcr100_dll_exit},
    {"fclose", I_msvcr100_dll_fclose},
    {"fflush", I_msvcr100_dll_fflush},
    {"fgets", I_msvcr100_dll_fgets},
    {"fopen_s", I_msvcr100_dll_fopen_s},
    {"fputs", I_msvcr100_dll_fputs},
    {"fread", I_msvcr100_dll_fread},
    {"free", I_msvcr100_dll_free},
    {"frexp", I_msvcr100_dll_frexp},
    {"fseek", I_msvcr100_dll_fseek},
    {"ftell", I_msvcr100_dll_ftell},
    {"fwrite", I_msvcr100_dll_fwrite},
    {"getenv", I_msvcr100_dll_getenv},
    {"ldexp", I_msvcr100_dll_ldexp},
    {"localeconv", I_msvcr100_dll_localeconv},
    {"malloc", I_msvcr100_dll_malloc},
    {"modf", I_msvcr100_dll_modf},
    {"qsort", I_msvcr100_dll_qsort},
    {"rand", I_msvcr100_dll_rand},
    {"realloc", I_msvcr100_dll_realloc},
    {"rewind", I_msvcr100_dll_rewind},
    {"srand", I_msvcr100_dll_srand},
    {"strcat_s", I_msvcr100_dll_strcat_s},
    {"strcmp", I_msvcr100_dll_strcmp},
    {"strcpy_s", I_msvcr100_dll_strcpy_s},
    {"strcspn", I_msvcr100_dll_strcspn},
    {"strlen", I_msvcr100_dll_strlen},
    {"strncat_s", I_msvcr100_dll_strncat_s},
    {"strncmp", I_msvcr100_dll_strncmp},
    {"strncpy", I_msvcr100_dll_strncpy},
    {"strncpy_s", I_msvcr100_dll_strncpy_s},
    {"strspn", I_msvcr100_dll_strspn},
    {"strtod", I_msvcr100_dll_strtod},
    {"strtok_s", I_msvcr100_dll_strtok_s},
    {"strtol", I_msvcr100_dll_strtol},
    {"strtoul", I_msvcr100_dll_strtoul},
    {"tolower", I_msvcr100_dll_tolower},
    {"toupper", I_msvcr100_dll_toupper},
    {"wcscat_s", I_msvcr100_dll_wcscat_s},
    {"wcschr", I_msvcr100_dll_wcschr},
    {"wcscpy_s", I_msvcr100_dll_wcscpy_s},
    {"wcsncmp", I_msvcr100_dll_wcsncmp},
    {"wcsncpy_s", I_msvcr100_dll_wcsncpy_s},
    {"wcsrtombs_s", I_msvcr100_dll_wcsrtombs_s},
    {NULL, NULL}
};
gfn msvcr100_bridge_lookup(const char *sym) {
    for (int i = 0; g_msvcr_table[i].name; i++)
        if (strcmp(g_msvcr_table[i].name, sym) == 0) return g_msvcr_table[i].fn;
    return NULL;
}
