/*
 * R package audio.transcribe
 *
 * This header is force-included (-include) in every C and C++ file of transcribe.cpp and ggml
 * when they are built with cmake for the R package (cmake option TRANSCRIBE_R_PACKAGE).
 *
 * Compiled code in R packages should not write to stdout/stderr nor terminate R
 * (Writing R Extensions, section 'Writing portable packages'). This header redirects
 *  - printf/fprintf/fputs/... on stdout and stderr, std::cout and std::cerr
 *    to the R package, which buffers the text and prints it on the R console from the main R thread
 *  - abort() to an R error (on the main R thread)
 * The functions are implemented in src/rcpp_transcribe.cpp
 * Writing to other files (FILE *) goes to the C library as usual.
 */
#ifndef TRANSCRIBE_R_COMPAT_H
#define TRANSCRIBE_R_COMPAT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __cplusplus
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#endif

#if defined(__GNUC__) || defined(__clang__)
#define TRANSCRIBE_R_NORETURN __attribute__((noreturn))
#else
#define TRANSCRIBE_R_NORETURN
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The addresses of these 2 variables are used as the FILE * of stdout and stderr */
extern char transcribe_r_stdout_tag;
extern char transcribe_r_stderr_tag;

int    transcribe_r_vfprintf(FILE *stream, const char *format, va_list ap);
int    transcribe_r_fprintf(FILE *stream, const char *format, ...);
int    transcribe_r_vprintf(const char *format, va_list ap);
int    transcribe_r_printf(const char *format, ...);
int    transcribe_r_fputs(const char *s, FILE *stream);
int    transcribe_r_puts(const char *s);
int    transcribe_r_fputc(int c, FILE *stream);
int    transcribe_r_putchar(int c);
size_t transcribe_r_fwrite(const void *ptr, size_t size, size_t n, FILE *stream);
int    transcribe_r_fflush(FILE *stream);
TRANSCRIBE_R_NORETURN void transcribe_r_abort(void);

#ifdef __cplusplus
}
extern std::ostream transcribe_r_cout;
extern std::ostream transcribe_r_cerr;
/* such that std::fprintf, std::abort, std::cerr, ... also work after the defines below */
namespace std {
    using ::transcribe_r_vfprintf;
    using ::transcribe_r_fprintf;
    using ::transcribe_r_vprintf;
    using ::transcribe_r_printf;
    using ::transcribe_r_fputs;
    using ::transcribe_r_puts;
    using ::transcribe_r_fputc;
    using ::transcribe_r_putchar;
    using ::transcribe_r_fwrite;
    using ::transcribe_r_fflush;
    using ::transcribe_r_abort;
    using ::transcribe_r_cout;
    using ::transcribe_r_cerr;
}
#endif

#ifndef TRANSCRIBE_R_COMPAT_DECLARATIONS_ONLY
#undef stdout
#undef stderr
#define stdout ((FILE *) &transcribe_r_stdout_tag)
#define stderr ((FILE *) &transcribe_r_stderr_tag)

#undef vfprintf
#undef fprintf
#undef vprintf
#undef printf
#undef fputs
#undef puts
#undef fputc
#undef putc
#undef putchar
#undef fwrite
#undef fflush
#define vfprintf(...) transcribe_r_vfprintf(__VA_ARGS__)
#define fprintf(...)  transcribe_r_fprintf(__VA_ARGS__)
#define vprintf(...)  transcribe_r_vprintf(__VA_ARGS__)
#define printf(...)   transcribe_r_printf(__VA_ARGS__)
#define fputs(...)    transcribe_r_fputs(__VA_ARGS__)
#define puts(...)     transcribe_r_puts(__VA_ARGS__)
#define fputc(...)    transcribe_r_fputc(__VA_ARGS__)
#define putc(...)     transcribe_r_fputc(__VA_ARGS__)
#define putchar(...)  transcribe_r_putchar(__VA_ARGS__)
#define fwrite(...)   transcribe_r_fwrite(__VA_ARGS__)
#define fflush(...)   transcribe_r_fflush(__VA_ARGS__)
#define abort()       transcribe_r_abort()

#ifdef __cplusplus
#define cout transcribe_r_cout
#define cerr transcribe_r_cerr
#endif
#endif /* TRANSCRIBE_R_COMPAT_DECLARATIONS_ONLY */

#endif /* TRANSCRIBE_R_COMPAT_H */
