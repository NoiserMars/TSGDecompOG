#ifndef MSL_STDARG_H
#define MSL_STDARG_H

// PowerPC EABI <stdarg.h> from MSL: va_list structure and va_ macros.
// NOTE: declared here because the project builds with -nodefaults and cannot include the MSL header directly.
extern "C" {
typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char *input_arg_area;
    char *reg_save_area;
} va_list[1];
void *__va_arg(void *, int);
}
#define va_start(ap, fmt) ((void)fmt, __builtin_va_info(&ap))
#define va_arg(ap, t) (*((t *)__va_arg(ap, _var_arg_typeof(t))))
#define va_end(ap) ((void)0)

#endif
