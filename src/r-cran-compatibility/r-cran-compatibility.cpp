/*
 * R package audio.transcribe
 *
 * Implementation of the functions of r-cran-compatibility.h
 *  - output of transcribe.cpp and ggml on stdout/stderr, std::cout and std::cerr is buffered
 *    instead of written to the C stdout/stderr
 *  - the log messages of transcribe.cpp are put in the same buffer such that all messages stay in the order they were written
 *  - r_cran_compatibility_flush shows the buffered messages on the R console, from the main R thread
 *  - abort() gives an R error on the main R thread
 *  - CTRL+C / ESC in R interrupts a transcription
 * The functions writing to the buffer can be called from any thread, they do not call the R API.
 */
/* R_NO_REMAP: no macros like length(x) from Rinternals.h, these break the C++ standard headers (libc++ on macOS) */
#define R_NO_REMAP
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Print.h>
#include <R_ext/Utils.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <exception>
#include <mutex>
#include <ostream>
#include <streambuf>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "transcribe.h"
#define R_CRAN_COMPATIBILITY_DECLARATIONS_ONLY
#include "r-cran-compatibility.h"

static std::mutex r_cran_compatibility_mutex;
static std::vector<std::pair<int, std::string> > r_cran_compatibility_buffer;
/* The package is loaded on the main R thread */
static const std::thread::id r_cran_compatibility_main_thread = std::this_thread::get_id();

extern "C" {
char r_cran_compatibility_stdout_tag = 0;
char r_cran_compatibility_stderr_tag = 0;
}

void r_cran_compatibility_log(int level, const char *text, size_t n, bool continued) {
    if (text == NULL || n == 0) return;
    std::lock_guard<std::mutex> lock(r_cran_compatibility_mutex);
    if (r_cran_compatibility_buffer.size() > 10000) return;
    if (continued && !r_cran_compatibility_buffer.empty()) {
        r_cran_compatibility_buffer.back().second.append(text, n);
        return;
    }
    r_cran_compatibility_buffer.push_back(std::make_pair(level, std::string(text, n)));
}

std::string r_cran_compatibility_flush(int verbose) {
    std::vector<std::pair<int, std::string> > msgs;
    {
        std::lock_guard<std::mutex> lock(r_cran_compatibility_mutex);
        msgs.swap(r_cran_compatibility_buffer);
    }
    std::string errors;
    for (size_t i = 0; i < msgs.size(); i++) {
        int level = msgs[i].first;
        std::string msg = msgs[i].second;
        while (!msg.empty() && (msg[msg.size() - 1] == '\n' || msg[msg.size() - 1] == '\r')) {
            msg.erase(msg.size() - 1);
        }
        if (msg.empty()) continue;
        bool error = level == R_CRAN_COMPATIBILITY_LEVEL_ERROR || level == R_CRAN_COMPATIBILITY_LEVEL_STDERR;
        if (error) {
            if (!errors.empty()) errors += "\n";
            errors += msg;
        }
        bool show = false;
        if (error || level == R_CRAN_COMPATIBILITY_LEVEL_WARN) show = verbose >= 1;
        else if (level == R_CRAN_COMPATIBILITY_LEVEL_INFO || level == R_CRAN_COMPATIBILITY_LEVEL_STDOUT) show = verbose >= 2;
        else show = verbose >= 3;
        if (show) {
            Rprintf("%s\n", msg.c_str());
        }
    }
    return errors;
}

/*
 * Writing to stdout/stderr
 */
static int r_cran_compatibility_console_level(FILE *stream) {
    if (stream == (FILE *) &r_cran_compatibility_stderr_tag) return R_CRAN_COMPATIBILITY_LEVEL_STDERR;
    if (stream == (FILE *) &r_cran_compatibility_stdout_tag) return R_CRAN_COMPATIBILITY_LEVEL_STDOUT;
    return -1;
}

static void r_cran_compatibility_console_write(int level, const char *text, size_t n) {
    if (text == NULL || n == 0) return;
    /* text which does not end with a newline is continued by the next write on the same stream */
    bool continued = false;
    {
        std::lock_guard<std::mutex> lock(r_cran_compatibility_mutex);
        if (!r_cran_compatibility_buffer.empty() && r_cran_compatibility_buffer.back().first == level) {
            const std::string &last = r_cran_compatibility_buffer.back().second;
            continued = !last.empty() && last[last.size() - 1] != '\n';
        }
    }
    r_cran_compatibility_log(level, text, n, continued);
}

extern "C" int r_cran_compatibility_vfprintf(FILE *stream, const char *format, va_list ap) {
    int level = r_cran_compatibility_console_level(stream);
    if (level < 0) return std::vfprintf(stream, format, ap);
    va_list ap2;
    va_copy(ap2, ap);
    char buf[1024];
    int n = std::vsnprintf(buf, sizeof(buf), format, ap);
    if (n < 0) {
        va_end(ap2);
        return n;
    }
    if ((size_t) n < sizeof(buf)) {
        r_cran_compatibility_console_write(level, buf, (size_t) n);
    } else {
        std::vector<char> big((size_t) n + 1);
        std::vsnprintf(big.data(), big.size(), format, ap2);
        r_cran_compatibility_console_write(level, big.data(), (size_t) n);
    }
    va_end(ap2);
    return n;
}
extern "C" int r_cran_compatibility_fprintf(FILE *stream, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int n = r_cran_compatibility_vfprintf(stream, format, ap);
    va_end(ap);
    return n;
}
extern "C" int r_cran_compatibility_vprintf(const char *format, va_list ap) {
    return r_cran_compatibility_vfprintf((FILE *) &r_cran_compatibility_stdout_tag, format, ap);
}
extern "C" int r_cran_compatibility_printf(const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int n = r_cran_compatibility_vfprintf((FILE *) &r_cran_compatibility_stdout_tag, format, ap);
    va_end(ap);
    return n;
}
extern "C" int r_cran_compatibility_fputs(const char *s, FILE *stream) {
    int level = r_cran_compatibility_console_level(stream);
    if (level < 0) return std::fputs(s, stream);
    r_cran_compatibility_console_write(level, s, std::strlen(s));
    return 1;
}
extern "C" int r_cran_compatibility_puts(const char *s) {
    r_cran_compatibility_console_write(R_CRAN_COMPATIBILITY_LEVEL_STDOUT, s, std::strlen(s));
    r_cran_compatibility_console_write(R_CRAN_COMPATIBILITY_LEVEL_STDOUT, "\n", 1);
    return 1;
}
extern "C" int r_cran_compatibility_fputc(int c, FILE *stream) {
    int level = r_cran_compatibility_console_level(stream);
    if (level < 0) return std::fputc(c, stream);
    char ch = (char) c;
    r_cran_compatibility_console_write(level, &ch, 1);
    return c;
}
extern "C" int r_cran_compatibility_putchar(int c) {
    return r_cran_compatibility_fputc(c, (FILE *) &r_cran_compatibility_stdout_tag);
}
extern "C" size_t r_cran_compatibility_fwrite(const void *ptr, size_t size, size_t n, FILE *stream) {
    int level = r_cran_compatibility_console_level(stream);
    if (level < 0) return std::fwrite(ptr, size, n, stream);
    r_cran_compatibility_console_write(level, (const char *) ptr, size * n);
    return n;
}
extern "C" int r_cran_compatibility_fflush(FILE *stream) {
    if (stream == NULL) return 0;
    if (r_cran_compatibility_console_level(stream) < 0) return std::fflush(stream);
    return 0;
}

/*
 * std::cout and std::cerr
 */
class r_cran_compatibility_streambuf : public std::streambuf {
public:
    explicit r_cran_compatibility_streambuf(int level) : level(level) {}
protected:
    int overflow(int c) override {
        if (c != traits_type::eof()) {
            char ch = (char) c;
            r_cran_compatibility_console_write(level, &ch, 1);
        }
        return traits_type::not_eof(c);
    }
    std::streamsize xsputn(const char *s, std::streamsize n) override {
        r_cran_compatibility_console_write(level, s, (size_t) n);
        return n;
    }
private:
    int level;
};
static r_cran_compatibility_streambuf r_cran_compatibility_cout_buf(R_CRAN_COMPATIBILITY_LEVEL_STDOUT);
static r_cran_compatibility_streambuf r_cran_compatibility_cerr_buf(R_CRAN_COMPATIBILITY_LEVEL_STDERR);
std::ostream r_cran_compatibility_cout(&r_cran_compatibility_cout_buf);
std::ostream r_cran_compatibility_cerr(&r_cran_compatibility_cerr_buf);

/*
 * abort() in transcribe.cpp / ggml (e.g. a failed GGML_ASSERT)
 *  - on the main R thread: an R error with the messages written to stderr before the abort
 *  - on another thread (e.g. a ggml worker thread): R's API can not be used there, std::terminate() as with abort()
 */
extern "C" void r_cran_compatibility_abort(void) {
    if (std::this_thread::get_id() != r_cran_compatibility_main_thread) {
        std::terminate();
    }
    static char msg[8192];
    {
        std::string errors = r_cran_compatibility_flush(0);
        std::string text = "transcribe.cpp / ggml stopped with a fatal error";
        if (!errors.empty()) text += ":\n" + errors;
        std::snprintf(msg, sizeof(msg), "%s", text.c_str());
    }
    Rf_error("%s", msg);
}

/*
 * Logging: transcribe.cpp calls the callback from any thread, the messages are buffered.
 * The buffer is shown on the R console from the main R thread (r_cran_compatibility_flush) after
 * each call into the library, as R's console functions can not be called from other threads.
 */
static void r_cran_compatibility_transcribe_log_callback(transcribe_log_level level, const char *msg, void *userdata) {
    if (msg == NULL) return;
    int r_level;
    switch (level) {
        case TRANSCRIBE_LOG_LEVEL_ERROR: r_level = R_CRAN_COMPATIBILITY_LEVEL_ERROR; break;
        case TRANSCRIBE_LOG_LEVEL_WARN:  r_level = R_CRAN_COMPATIBILITY_LEVEL_WARN;  break;
        case TRANSCRIBE_LOG_LEVEL_INFO:  r_level = R_CRAN_COMPATIBILITY_LEVEL_INFO;  break;
        default:                         r_level = R_CRAN_COMPATIBILITY_LEVEL_DEBUG; break;
    }
    r_cran_compatibility_log(r_level, msg, std::strlen(msg), level == TRANSCRIBE_LOG_LEVEL_CONT);
}

void r_cran_compatibility_transcribe_log_init() {
    static bool installed = false;
    if (!installed) {
        transcribe_log_set(r_cran_compatibility_transcribe_log_callback, NULL);
        installed = true;
    }
}

/*
 * Abort callback: the callback is invoked on the thread which calls transcribe_run, which is the R main thread.
 * R_CheckUserInterrupt is run with R_ToplevelExec such that an interrupt does not jump out of transcribe.cpp.
 */
static void r_cran_compatibility_transcribe_check_interrupt(void *dummy) {
    R_CheckUserInterrupt();
}
bool r_cran_compatibility_transcribe_interrupt(void *user_data) {
    bool *interrupted = (bool *)user_data;
    if (!R_ToplevelExec(r_cran_compatibility_transcribe_check_interrupt, NULL)) {
        *interrupted = true;
        return true;
    }
    return false;
}
