/*
 * R package audio.transcribe
 *
 * This header is force-included (-include) in every C and C++ file of transcribe.cpp and ggml
 * when they are built with cmake for the R package (cmake option R_CRAN_COMPATIBILITY).
 *
 * Compiled code in R packages should not write to stdout/stderr nor terminate R
 * (Writing R Extensions, section 'Writing portable packages'). This header redirects
 *  - printf/fprintf/fputs/... on stdout and stderr, std::cout and std::cerr
 *    to the R package, which buffers the text and prints it on the R console from the main R thread
 *  - abort() to an R error (on the main R thread)
 * The functions are implemented in src/r-cran-compatibility/r-cran-compatibility.cpp
 * Writing to other files (FILE *) goes to the C library as usual.
 */
#ifndef R_CRAN_COMPATIBILITY_H
#define R_CRAN_COMPATIBILITY_H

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
#define R_CRAN_COMPATIBILITY_NORETURN __attribute__((noreturn))
#else
#define R_CRAN_COMPATIBILITY_NORETURN
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The addresses of these 2 variables are used as the FILE * of stdout and stderr */
extern char r_cran_compatibility_stdout_tag;
extern char r_cran_compatibility_stderr_tag;

int    r_cran_compatibility_vfprintf(FILE *stream, const char *format, va_list ap);
int    r_cran_compatibility_fprintf(FILE *stream, const char *format, ...);
int    r_cran_compatibility_vprintf(const char *format, va_list ap);
int    r_cran_compatibility_printf(const char *format, ...);
int    r_cran_compatibility_fputs(const char *s, FILE *stream);
int    r_cran_compatibility_puts(const char *s);
int    r_cran_compatibility_fputc(int c, FILE *stream);
int    r_cran_compatibility_putchar(int c);
size_t r_cran_compatibility_fwrite(const void *ptr, size_t size, size_t n, FILE *stream);
int    r_cran_compatibility_fflush(FILE *stream);
R_CRAN_COMPATIBILITY_NORETURN void r_cran_compatibility_abort(void);

#ifdef __cplusplus
}
/*
 * Buffer with the messages for the R console, shown from the main R thread with r_cran_compatibility_flush.
 * The levels of the messages, writing to stdout/stderr gives messages with level STDOUT/STDERR.
 */
#define R_CRAN_COMPATIBILITY_LEVEL_DEBUG  0
#define R_CRAN_COMPATIBILITY_LEVEL_INFO   1
#define R_CRAN_COMPATIBILITY_LEVEL_WARN   2
#define R_CRAN_COMPATIBILITY_LEVEL_ERROR  3
#define R_CRAN_COMPATIBILITY_LEVEL_STDOUT 4
#define R_CRAN_COMPATIBILITY_LEVEL_STDERR 5
#include <string>
/* Add a message to the buffer (from any thread), continued = TRUE appends the text to the last message */
void r_cran_compatibility_log(int level, const char *text, size_t n, bool continued);
/*
 * Show the buffered messages on the R console and empty the buffer, only call this from the main R thread
 *  - verbose = 0: show nothing
 *  - verbose = 1: show warnings and errors (including stderr)
 *  - verbose = 2: also show informational messages (including stdout)
 *  - verbose = 3: also show debug messages
 * Returns the error messages (level ERROR and STDERR), to be added to an R error message
 */
std::string r_cran_compatibility_flush(int verbose);
/*
 * Send the log messages of transcribe.cpp (and ggml) to the message buffer,
 * which r_cran_compatibility_flush shows on the R console. Call this before each call into transcribe.cpp.
 */
void r_cran_compatibility_transcribe_log_init();

/*
 * Abort callback for transcribe_set_abort_callback: allows to interrupt a transcription with CTRL+C / ESC in R.
 * user_data is a bool * which is set to true if the user interrupted.
 */
bool r_cran_compatibility_transcribe_interrupt(void *user_data);

extern std::ostream r_cran_compatibility_cout;
extern std::ostream r_cran_compatibility_cerr;
/* such that std::fprintf, std::abort, std::cerr, ... also work after the defines below */
namespace std {
    using ::r_cran_compatibility_vfprintf;
    using ::r_cran_compatibility_fprintf;
    using ::r_cran_compatibility_vprintf;
    using ::r_cran_compatibility_printf;
    using ::r_cran_compatibility_fputs;
    using ::r_cran_compatibility_puts;
    using ::r_cran_compatibility_fputc;
    using ::r_cran_compatibility_putchar;
    using ::r_cran_compatibility_fwrite;
    using ::r_cran_compatibility_fflush;
    using ::r_cran_compatibility_abort;
    using ::r_cran_compatibility_cout;
    using ::r_cran_compatibility_cerr;
}
#endif

#ifndef R_CRAN_COMPATIBILITY_DECLARATIONS_ONLY
#undef stdout
#undef stderr
#define stdout ((FILE *) &r_cran_compatibility_stdout_tag)
#define stderr ((FILE *) &r_cran_compatibility_stderr_tag)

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
#define vfprintf(...) r_cran_compatibility_vfprintf(__VA_ARGS__)
#define fprintf(...)  r_cran_compatibility_fprintf(__VA_ARGS__)
#define vprintf(...)  r_cran_compatibility_vprintf(__VA_ARGS__)
#define printf(...)   r_cran_compatibility_printf(__VA_ARGS__)
#define fputs(...)    r_cran_compatibility_fputs(__VA_ARGS__)
#define puts(...)     r_cran_compatibility_puts(__VA_ARGS__)
#define fputc(...)    r_cran_compatibility_fputc(__VA_ARGS__)
#define putc(...)     r_cran_compatibility_fputc(__VA_ARGS__)
#define putchar(...)  r_cran_compatibility_putchar(__VA_ARGS__)
#define fwrite(...)   r_cran_compatibility_fwrite(__VA_ARGS__)
#define fflush(...)   r_cran_compatibility_fflush(__VA_ARGS__)
#define abort()       r_cran_compatibility_abort()

#ifdef __cplusplus
#define cout r_cran_compatibility_cout
#define cerr r_cran_compatibility_cerr
#endif
#endif /* R_CRAN_COMPATIBILITY_DECLARATIONS_ONLY */

#endif /* R_CRAN_COMPATIBILITY_H */
