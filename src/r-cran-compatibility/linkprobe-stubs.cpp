/*
 * R package audio.transcribe
 *
 * Definitions of the functions of r-cran-compatibility.h for the transcribe-linkprobe executable only.
 * The executable is never run, it is only linked such that tools/makevars.R can find out what the
 * R package needs to link to. The R package itself has the real definitions in src/r-cran-compatibility/r-cran-compatibility.cpp
 */
#include <ostream>

extern "C" {
char r_cran_compatibility_stdout_tag = 0;
char r_cran_compatibility_stderr_tag = 0;
int    r_cran_compatibility_vfprintf(FILE *stream, const char *format, va_list ap) { return 0; }
int    r_cran_compatibility_fprintf(FILE *stream, const char *format, ...) { return 0; }
int    r_cran_compatibility_vprintf(const char *format, va_list ap) { return 0; }
int    r_cran_compatibility_printf(const char *format, ...) { return 0; }
int    r_cran_compatibility_fputs(const char *s, FILE *stream) { return 0; }
int    r_cran_compatibility_puts(const char *s) { return 0; }
int    r_cran_compatibility_fputc(int c, FILE *stream) { return c; }
int    r_cran_compatibility_putchar(int c) { return c; }
size_t r_cran_compatibility_fwrite(const void *ptr, size_t size, size_t n, FILE *stream) { return n; }
int    r_cran_compatibility_fflush(FILE *stream) { return 0; }
void   r_cran_compatibility_abort(void) { for (;;) {} }
}
std::ostream r_cran_compatibility_cout(nullptr);
std::ostream r_cran_compatibility_cerr(nullptr);
