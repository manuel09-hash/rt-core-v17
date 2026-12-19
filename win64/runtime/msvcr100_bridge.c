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
extern void I_msvcr100_dll__fpclass(CPU *c);
extern void I_api_ms_win_crt_stdio_l1_1_0_dll__fseeki64(CPU *c);
void I_msvcr100_dll__fseeki64(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll__fseeki64(c); }
extern void I_api_ms_win_crt_time_l1_1_0_dll__ftime64(CPU *c);
void I_msvcr100_dll__ftime64(CPU *c) { I_api_ms_win_crt_time_l1_1_0_dll__ftime64(c); }
extern void I_api_ms_win_crt_time_l1_1_0_dll__gmtime64_s(CPU *c);
void I_msvcr100_dll__gmtime64_s(CPU *c) { I_api_ms_win_crt_time_l1_1_0_dll__gmtime64_s(c); }
extern void I_msvcr100_dll__hypot(CPU *c);
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__initterm(CPU *c);
void I_msvcr100_dll__initterm(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__initterm(c); }
extern void I_api_ms_win_crt_runtime_l1_1_0_dll__initterm_e(CPU *c);
void I_msvcr100_dll__initterm_e(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__initterm_e(c); }
extern void I_msvcr100_dll__ismbblead(CPU *c);
extern void I_api_ms_win_crt_math_l1_1_0_dll__isnan(CPU *c);
void I_msvcr100_dll__isnan(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll__isnan(c); }
extern void I_msvcr100_dll__itoa_s(CPU *c);
extern void I_msvcr100_dll__lock(CPU *c);
extern void I_msvcr100_dll__onexit(CPU *c);
extern void I_msvcr100_dll__purecall(CPU *c);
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
extern void I_msvcr100_dll__wcsicoll(CPU *c);
extern void I_msvcr100_dll__wcslwr_s(CPU *c);
extern void I_msvcr100_dll__wcsnicmp(CPU *c);
extern void I_msvcr100_dll__wcstoui64(CPU *c);
extern void I_api_ms_win_crt_stdio_l1_1_0_dll__wfopen_s(CPU *c);
void I_msvcr100_dll__wfopen_s(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll__wfopen_s(c); }
extern void I_msvcr100_dll__wmkdir(CPU *c);
extern void I_api_ms_win_crt_convert_l1_1_0_dll__wtof(CPU *c);
void I_msvcr100_dll__wtof(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll__wtof(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll__wtoi(CPU *c);
void I_msvcr100_dll__wtoi(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll__wtoi(c); }
extern void I_msvcr100_dll__wtoi64(CPU *c);
extern void I_api_ms_win_crt_runtime_l1_1_0_dll_abort(CPU *c);
void I_msvcr100_dll_abort(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll_abort(c); }
extern void I_msvcr100_dll_acos(CPU *c);
extern void I_msvcr100_dll_acosf(CPU *c);
extern void I_msvcr100_dll_asin(CPU *c);
extern void I_msvcr100_dll_asinf(CPU *c);
extern void I_msvcr100_dll_atan(CPU *c);
extern void I_msvcr100_dll_atan2(CPU *c);
extern void I_msvcr100_dll_atan2f(CPU *c);
extern void I_msvcr100_dll_atanf(CPU *c);
extern void I_api_ms_win_crt_convert_l1_1_0_dll_atof(CPU *c);
void I_msvcr100_dll_atof(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_atof(c); }
extern void I_api_ms_win_crt_convert_l1_1_0_dll_atoi(CPU *c);
void I_msvcr100_dll_atoi(CPU *c) { I_api_ms_win_crt_convert_l1_1_0_dll_atoi(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_calloc(CPU *c);
void I_msvcr100_dll_calloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_calloc(c); }
extern void I_msvcr100_dll_ceil(CPU *c);
extern void I_msvcr100_dll_ceilf(CPU *c);
extern void I_msvcr100_dll_cos(CPU *c);
extern void I_msvcr100_dll_cosf(CPU *c);
extern void I_api_ms_win_crt_runtime_l1_1_0_dll_exit(CPU *c);
void I_msvcr100_dll_exit(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll_exit(c); }
extern void I_msvcr100_dll_exp(CPU *c);
extern void I_msvcr100_dll_expf(CPU *c);
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fclose(CPU *c);
void I_msvcr100_dll_fclose(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fclose(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fflush(CPU *c);
void I_msvcr100_dll_fflush(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fflush(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_fgets(CPU *c);
void I_msvcr100_dll_fgets(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_fgets(c); }
extern void I_msvcr100_dll_floor(CPU *c);
extern void I_msvcr100_dll_floorf(CPU *c);
extern void I_msvcr100_dll_fmod(CPU *c);
extern void I_msvcr100_dll_fmodf(CPU *c);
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
extern void I_msvcr100_dll_log(CPU *c);
extern void I_msvcr100_dll_log10(CPU *c);
extern void I_msvcr100_dll_log10f(CPU *c);
extern void I_msvcr100_dll_logf(CPU *c);
extern void I_api_ms_win_crt_heap_l1_1_0_dll_malloc(CPU *c);
void I_msvcr100_dll_malloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_malloc(c); }
extern void I_msvcr100_dll_memcmp(CPU *c);
extern void I_msvcr100_dll_memcpy(CPU *c);
extern void I_msvcr100_dll_memmove(CPU *c);
extern void I_msvcr100_dll_memset(CPU *c);
extern void I_api_ms_win_crt_math_l1_1_0_dll_modf(CPU *c);
void I_msvcr100_dll_modf(CPU *c) { I_api_ms_win_crt_math_l1_1_0_dll_modf(c); }
extern void I_msvcr100_dll_pow(CPU *c);
extern void I_msvcr100_dll_powf(CPU *c);
extern void I_api_ms_win_crt_utility_l1_1_0_dll_qsort(CPU *c);
void I_msvcr100_dll_qsort(CPU *c) { I_api_ms_win_crt_utility_l1_1_0_dll_qsort(c); }
extern void I_api_ms_win_crt_utility_l1_1_0_dll_rand(CPU *c);
void I_msvcr100_dll_rand(CPU *c) { I_api_ms_win_crt_utility_l1_1_0_dll_rand(c); }
extern void I_api_ms_win_crt_heap_l1_1_0_dll_realloc(CPU *c);
void I_msvcr100_dll_realloc(CPU *c) { I_api_ms_win_crt_heap_l1_1_0_dll_realloc(c); }
extern void I_api_ms_win_crt_stdio_l1_1_0_dll_rewind(CPU *c);
void I_msvcr100_dll_rewind(CPU *c) { I_api_ms_win_crt_stdio_l1_1_0_dll_rewind(c); }
extern void I_msvcr100_dll_sin(CPU *c);
extern void I_msvcr100_dll_sinf(CPU *c);
extern void I_msvcr100_dll_sqrt(CPU *c);
extern void I_msvcr100_dll_sqrtf(CPU *c);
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
extern void I_msvcr100_dll_tan(CPU *c);
extern void I_msvcr100_dll_tanf(CPU *c);
extern void I_msvcr100_dll_tanhf(CPU *c);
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
    {"_fpclass", I_msvcr100_dll__fpclass},
    {"_fseeki64", I_msvcr100_dll__fseeki64},
    {"_ftime64", I_msvcr100_dll__ftime64},
    {"_gmtime64_s", I_msvcr100_dll__gmtime64_s},
    {"_hypot", I_msvcr100_dll__hypot},
    {"_initterm", I_msvcr100_dll__initterm},
    {"_initterm_e", I_msvcr100_dll__initterm_e},
    {"_ismbblead", I_msvcr100_dll__ismbblead},
    {"_isnan", I_msvcr100_dll__isnan},
    {"_itoa_s", I_msvcr100_dll__itoa_s},
    {"_lock", I_msvcr100_dll__lock},
    {"_onexit", I_msvcr100_dll__onexit},
    {"_purecall", I_msvcr100_dll__purecall},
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
    {"_wcsicoll", I_msvcr100_dll__wcsicoll},
    {"_wcslwr_s", I_msvcr100_dll__wcslwr_s},
    {"_wcsnicmp", I_msvcr100_dll__wcsnicmp},
    {"_wcstoui64", I_msvcr100_dll__wcstoui64},
    {"_wfopen_s", I_msvcr100_dll__wfopen_s},
    {"_wmkdir", I_msvcr100_dll__wmkdir},
    {"_wtof", I_msvcr100_dll__wtof},
    {"_wtoi", I_msvcr100_dll__wtoi},
    {"_wtoi64", I_msvcr100_dll__wtoi64},
    {"abort", I_msvcr100_dll_abort},
    {"acos", I_msvcr100_dll_acos},
    {"acosf", I_msvcr100_dll_acosf},
    {"asin", I_msvcr100_dll_asin},
    {"asinf", I_msvcr100_dll_asinf},
    {"atan", I_msvcr100_dll_atan},
    {"atan2", I_msvcr100_dll_atan2},
    {"atan2f", I_msvcr100_dll_atan2f},
    {"atanf", I_msvcr100_dll_atanf},
    {"atof", I_msvcr100_dll_atof},
    {"atoi", I_msvcr100_dll_atoi},
    {"calloc", I_msvcr100_dll_calloc},
    {"ceil", I_msvcr100_dll_ceil},
    {"ceilf", I_msvcr100_dll_ceilf},
    {"cos", I_msvcr100_dll_cos},
    {"cosf", I_msvcr100_dll_cosf},
    {"exit", I_msvcr100_dll_exit},
    {"exp", I_msvcr100_dll_exp},
    {"expf", I_msvcr100_dll_expf},
    {"fclose", I_msvcr100_dll_fclose},
    {"fflush", I_msvcr100_dll_fflush},
    {"fgets", I_msvcr100_dll_fgets},
    {"floor", I_msvcr100_dll_floor},
    {"floorf", I_msvcr100_dll_floorf},
    {"fmod", I_msvcr100_dll_fmod},
    {"fmodf", I_msvcr100_dll_fmodf},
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
    {"log", I_msvcr100_dll_log},
    {"log10", I_msvcr100_dll_log10},
    {"log10f", I_msvcr100_dll_log10f},
    {"logf", I_msvcr100_dll_logf},
    {"malloc", I_msvcr100_dll_malloc},
    {"memcmp", I_msvcr100_dll_memcmp},
    {"memcpy", I_msvcr100_dll_memcpy},
    {"memmove", I_msvcr100_dll_memmove},
    {"memset", I_msvcr100_dll_memset},
    {"modf", I_msvcr100_dll_modf},
    {"pow", I_msvcr100_dll_pow},
    {"powf", I_msvcr100_dll_powf},
    {"qsort", I_msvcr100_dll_qsort},
    {"rand", I_msvcr100_dll_rand},
    {"realloc", I_msvcr100_dll_realloc},
    {"rewind", I_msvcr100_dll_rewind},
    {"sin", I_msvcr100_dll_sin},
    {"sinf", I_msvcr100_dll_sinf},
    {"sqrt", I_msvcr100_dll_sqrt},
    {"sqrtf", I_msvcr100_dll_sqrtf},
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
    {"tan", I_msvcr100_dll_tan},
    {"tanf", I_msvcr100_dll_tanf},
    {"tanhf", I_msvcr100_dll_tanhf},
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

extern void I_api_ms_win_crt_runtime_l1_1_0_dll__beginthreadex(CPU *c);
void I_msvcr100_dll__beginthreadex(CPU *c) { I_api_ms_win_crt_runtime_l1_1_0_dll__beginthreadex(c); }
