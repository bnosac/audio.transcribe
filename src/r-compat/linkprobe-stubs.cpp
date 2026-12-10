/*
 * R package audio.transcribe
 *
 * Definitions of the functions of transcribe-r-compat.h for the transcribe-linkprobe executable only.
 * The executable is never run, it is only linked such that tools/makevars.R can find out what the
 * R package needs to link to. The R package itself has the real definitions in src/rcpp_transcribe.cpp
 */
#include <ostream>

extern "C" {
char transcribe_r_stdout_tag = 0;
char transcribe_r_stderr_tag = 0;
int    transcribe_r_vfprintf(FILE *stream, const char *format, va_list ap) { return 0; }
int    transcribe_r_fprintf(FILE *stream, const char *format, ...) { return 0; }
int    transcribe_r_vprintf(const char *format, va_list ap) { return 0; }
int    transcribe_r_printf(const char *format, ...) { return 0; }
int    transcribe_r_fputs(const char *s, FILE *stream) { return 0; }
int    transcribe_r_puts(const char *s) { return 0; }
int    transcribe_r_fputc(int c, FILE *stream) { return c; }
int    transcribe_r_putchar(int c) { return c; }
size_t transcribe_r_fwrite(const void *ptr, size_t size, size_t n, FILE *stream) { return n; }
int    transcribe_r_fflush(FILE *stream) { return 0; }
void   transcribe_r_abort(void) { for (;;) {} }
}
std::ostream transcribe_r_cout(nullptr);
std::ostream transcribe_r_cerr(nullptr);
