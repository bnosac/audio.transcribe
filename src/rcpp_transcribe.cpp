#include <Rcpp.h>
#include <R_ext/Utils.h>
#include <cmath>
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
#include "wav.h"
#define R_CRAN_COMPATIBILITY_DECLARATIONS_ONLY
#include "r-cran-compatibility/r-cran-compatibility.h"

/*
 * Logging: transcribe.cpp (and ggml) messages are sent to a callback which buffers them.
 * The buffer is flushed to the R console on the main thread after each call into the library,
 * as R's console functions can not be called from other threads.
 */
static std::mutex transcribe_log_mutex;
static std::vector<std::pair<int, std::string> > transcribe_log_buffer;
static bool transcribe_log_installed = false;

static void transcribe_r_log_callback(transcribe_log_level level, const char *msg, void *userdata) {
    if (msg == NULL) return;
    std::lock_guard<std::mutex> lock(transcribe_log_mutex);
    if (transcribe_log_buffer.size() > 10000) return;
    if (level == TRANSCRIBE_LOG_LEVEL_CONT && !transcribe_log_buffer.empty()) {
        transcribe_log_buffer.back().second += msg;
    } else {
        transcribe_log_buffer.push_back(std::make_pair((int)level, std::string(msg)));
    }
}

/*
 * Console output of transcribe.cpp and ggml
 *   transcribe.cpp and ggml are compiled with r-cran-compatibility/r-cran-compatibility.h force-included, which redirects
 *   writing to stdout/stderr (printf, fprintf, fputs, std::cout, std::cerr, ...) and abort() to the functions below.
 *   The text is added to the log buffer, stderr text as an error, stdout text as information.
 */
#define R_CRAN_COMPATIBILITY_LEVEL_STDOUT 100
#define R_CRAN_COMPATIBILITY_LEVEL_STDERR 101
extern "C" {
char r_cran_compatibility_stdout_tag = 0;
char r_cran_compatibility_stderr_tag = 0;
}
/* The package is loaded on the main R thread */
static const std::thread::id r_cran_compatibility_main_thread = std::this_thread::get_id();

static int r_cran_compatibility_console_level(FILE *stream) {
    if (stream == (FILE *) &r_cran_compatibility_stderr_tag) return R_CRAN_COMPATIBILITY_LEVEL_STDERR;
    if (stream == (FILE *) &r_cran_compatibility_stdout_tag) return R_CRAN_COMPATIBILITY_LEVEL_STDOUT;
    return -1;
}

static void r_cran_compatibility_console_write(int level, const char *text, size_t n) {
    if (text == NULL || n == 0) return;
    std::lock_guard<std::mutex> lock(transcribe_log_mutex);
    if (transcribe_log_buffer.size() > 10000) return;
    /* text which does not end with a newline is continued by the next write on the same stream */
    if (!transcribe_log_buffer.empty() && transcribe_log_buffer.back().first == level) {
        std::string &last = transcribe_log_buffer.back().second;
        if (!last.empty() && last[last.size() - 1] != '\n') {
            last.append(text, n);
            return;
        }
    }
    transcribe_log_buffer.push_back(std::make_pair(level, std::string(text, n)));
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

static std::string transcribe_log_flush(int verbose);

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
        std::string errors = transcribe_log_flush(0);
        std::string text = "transcribe.cpp / ggml stopped with a fatal error";
        if (!errors.empty()) text += ":\n" + errors;
        std::snprintf(msg, sizeof(msg), "%s", text.c_str());
    }
    Rf_error("%s", msg);
}

static void transcribe_log_init() {
    if (!transcribe_log_installed) {
        transcribe_log_set(transcribe_r_log_callback, NULL);
        transcribe_log_installed = true;
    }
}

/*
 * Print the buffered log messages and empty the buffer
 *  - verbose = 0: print nothing
 *  - verbose = 1: print warnings and errors
 *  - verbose = 2: also print informational messages
 *  - verbose = 3: also print debug messages
 * Returns the error messages, to be added to an R error message
 */
static std::string transcribe_log_flush(int verbose) {
    std::vector<std::pair<int, std::string> > msgs;
    {
        std::lock_guard<std::mutex> lock(transcribe_log_mutex);
        msgs.swap(transcribe_log_buffer);
    }
    std::string errors;
    for (size_t i = 0; i < msgs.size(); i++) {
        int level = msgs[i].first;
        std::string msg = msgs[i].second;
        while (!msg.empty() && (msg[msg.size() - 1] == '\n' || msg[msg.size() - 1] == '\r')) {
            msg.erase(msg.size() - 1);
        }
        if (msg.empty()) continue;
        if (level == TRANSCRIBE_LOG_LEVEL_ERROR || level == R_CRAN_COMPATIBILITY_LEVEL_STDERR) {
            if (!errors.empty()) errors += "\n";
            errors += msg;
        }
        bool show = false;
        if (level == TRANSCRIBE_LOG_LEVEL_ERROR || level == TRANSCRIBE_LOG_LEVEL_WARN || level == R_CRAN_COMPATIBILITY_LEVEL_STDERR) show = verbose >= 1;
        else if (level == TRANSCRIBE_LOG_LEVEL_INFO || level == R_CRAN_COMPATIBILITY_LEVEL_STDOUT) show = verbose >= 2;
        else show = verbose >= 3;
        if (show) {
            Rprintf("%s\n", msg.c_str());
        }
    }
    return errors;
}

static void transcribe_stop(const std::string &what, int status, int verbose) {
    std::string errors = transcribe_log_flush(verbose);
    std::string msg = what + ": " + transcribe_status_string(status);
    if (!errors.empty()) {
        msg += "\n" + errors;
    }
    Rcpp::stop(msg);
}

/*
 * A loaded model together with a session on it.
 * The session borrows the model, so the session is freed first.
 */
struct transcribe_r {
    struct transcribe_model *model;
    struct transcribe_session *session;
};

static void transcribe_r_finalizer(transcribe_r *x) {
    if (x != NULL) {
        if (x->session != NULL) transcribe_session_free(x->session);
        if (x->model != NULL) transcribe_model_free(x->model);
        delete x;
    }
}
typedef Rcpp::XPtr<transcribe_r, Rcpp::PreserveStorage, transcribe_r_finalizer, true> transcribe_r_ptr;

static transcribe_r *transcribe_get(SEXP model) {
    transcribe_r_ptr ptr(model);
    transcribe_r *x = ptr.get();
    if (x == NULL || x->model == NULL || x->session == NULL) {
        Rcpp::stop("The transcribe.cpp model is no longer loaded, reload it with transcribe()");
    }
    return x;
}

/*
 * Abort callback: allows to interrupt a transcription with CTRL+C / ESC in R.
 * The callback is invoked on the thread which calls transcribe_run, which is the R main thread.
 */
static void transcribe_check_interrupt(void *dummy) {
    R_CheckUserInterrupt();
}
static bool r_cran_compatibility_abort(void *user_data) {
    bool *interrupted = (bool *)user_data;
    if (!R_ToplevelExec(transcribe_check_interrupt, NULL)) {
        *interrupted = true;
        return true;
    }
    return false;
}

static std::string str_or_empty(const char *x) {
    return x == NULL ? std::string() : std::string(x);
}
static Rcpp::String utf8(const char *x) {
    return Rcpp::String(str_or_empty(x), CE_UTF8);
}
static const char *timestamp_kind_string(transcribe_timestamp_kind kind) {
    switch (kind) {
        case TRANSCRIBE_TIMESTAMPS_NONE: return "none";
        case TRANSCRIBE_TIMESTAMPS_AUTO: return "auto";
        case TRANSCRIBE_TIMESTAMPS_SEGMENT: return "segment";
        case TRANSCRIBE_TIMESTAMPS_WORD: return "word";
        case TRANSCRIBE_TIMESTAMPS_TOKEN: return "token";
    }
    return "unknown";
}
static const char *device_type_string(transcribe_device_type type) {
    switch (type) {
        case TRANSCRIBE_DEVICE_TYPE_CPU: return "cpu";
        case TRANSCRIBE_DEVICE_TYPE_GPU: return "gpu";
        case TRANSCRIBE_DEVICE_TYPE_IGPU: return "igpu";
        case TRANSCRIBE_DEVICE_TYPE_ACCEL: return "accel";
    }
    return "unknown";
}

// [[Rcpp::export]]
Rcpp::List transcribe_version_info() {
    transcribe_log_init();
    return Rcpp::List::create(
        Rcpp::Named("version") = str_or_empty(transcribe_version()),
        Rcpp::Named("commit") = str_or_empty(transcribe_version_commit()));
}

// [[Rcpp::export]]
Rcpp::DataFrame transcribe_device_list(int verbose = 0) {
    transcribe_log_init();
    int n = transcribe_device_count();
    if (n < 0) n = 0;
    Rcpp::IntegerVector index(n);
    Rcpp::CharacterVector name(n), description(n), kind(n), type(n), device_id(n), device_uuid(n);
    Rcpp::NumericVector memory_total(n), memory_free(n);
    for (int i = 0; i < n; i++) {
        struct transcribe_device_info info;
        transcribe_device_info_init(&info);
        index[i] = i;
        transcribe_device_t dev = transcribe_device_get(i);
        if (dev != NULL && transcribe_device_get_info(dev, &info) == TRANSCRIBE_OK) {
            name[i] = str_or_empty(info.name);
            description[i] = str_or_empty(info.description);
            kind[i] = str_or_empty(info.kind);
            type[i] = device_type_string(info.device_type);
            device_id[i] = info.device_id == NULL ? NA_STRING : Rcpp::String(info.device_id);
            device_uuid[i] = info.device_uuid == NULL ? NA_STRING : Rcpp::String(info.device_uuid);
            memory_total[i] = (double)info.memory_total;
            memory_free[i] = (double)info.memory_free;
        } else {
            name[i] = NA_STRING; description[i] = NA_STRING; kind[i] = NA_STRING; type[i] = NA_STRING;
            device_id[i] = NA_STRING; device_uuid[i] = NA_STRING;
            memory_total[i] = NA_REAL; memory_free[i] = NA_REAL;
        }
    }
    transcribe_log_flush(verbose);
    return Rcpp::DataFrame::create(
        Rcpp::Named("device") = index,
        Rcpp::Named("name") = name,
        Rcpp::Named("description") = description,
        Rcpp::Named("kind") = kind,
        Rcpp::Named("type") = type,
        Rcpp::Named("memory_total") = memory_total,
        Rcpp::Named("memory_free") = memory_free,
        Rcpp::Named("device_id") = device_id,
        Rcpp::Named("device_uuid") = device_uuid,
        Rcpp::Named("stringsAsFactors") = false);
}

// [[Rcpp::export]]
SEXP transcribe_load_model(std::string path, int backend = 0, int device = -1, bool no_mmap = false,
                           int threads = 0, int kv_type = 0, int n_ctx = 0, int verbose = 1) {
    transcribe_log_init();
    transcribe_log_flush(0);
    struct transcribe_model_load_params load_params;
    transcribe_model_load_params_init(&load_params);
    load_params.backend = (transcribe_backend_request)backend;
    load_params.no_mmap = no_mmap;
    if (device >= 0) {
        transcribe_device_t dev = transcribe_device_get(device);
        if (dev == NULL) {
            transcribe_log_flush(verbose);
            Rcpp::stop("Device %d does not exist, see transcribe_devices() for the list of available devices", device);
        }
        load_params.device = dev;
    }
    struct transcribe_model *model = NULL;
    transcribe_status status = transcribe_model_load_file(path.c_str(), &load_params, &model);
    if (status != TRANSCRIBE_OK || model == NULL) {
        transcribe_stop("Failed to load the model from " + path, status, verbose);
    }
    if ((transcribe_model_roles(model) & TRANSCRIBE_ROLE_ASR) == 0) {
        transcribe_model_free(model);
        transcribe_log_flush(verbose);
        Rcpp::stop("The model in " + path + " is not a speech recognition model (it is a voice activity detection, language identification, diarization or end-of-turn model), which is not supported by this package");
    }
    struct transcribe_session_params session_params;
    transcribe_session_params_init(&session_params);
    session_params.n_threads = threads;
    session_params.kv_type = (transcribe_kv_type)kv_type;
    session_params.n_ctx = n_ctx;
    struct transcribe_session *session = NULL;
    status = transcribe_session_init(model, &session_params, &session);
    if (status != TRANSCRIBE_OK || session == NULL) {
        transcribe_model_free(model);
        transcribe_stop("Failed to create a transcription session", status, verbose);
    }
    transcribe_r *x = new transcribe_r;
    x->model = model;
    x->session = session;
    transcribe_r_ptr ptr(x, true);
    transcribe_log_flush(verbose);
    return ptr;
}

// [[Rcpp::export]]
Rcpp::List transcribe_model_information(SEXP model) {
    transcribe_r *x = transcribe_get(model);
    const struct transcribe_model *m = x->model;
    struct transcribe_capabilities caps;
    transcribe_capabilities_init(&caps);
    transcribe_model_get_capabilities(m, &caps);
    Rcpp::CharacterVector languages(caps.n_languages > 0 ? caps.n_languages : 0);
    for (int i = 0; i < caps.n_languages; i++) {
        languages[i] = str_or_empty(caps.languages[i]);
    }
    Rcpp::CharacterVector targets(caps.n_translate_target_languages > 0 ? caps.n_translate_target_languages : 0);
    for (int i = 0; i < caps.n_translate_target_languages; i++) {
        targets[i] = str_or_empty(caps.translate_target_languages[i]);
    }
    const char *feature_names[] = {"initial_prompt", "temperature_fallback", "long_form", "cancellation",
                                   "punctuation", "itn", "diarize", "vocabulary", "prompt", "instruct",
                                   "prefix", "style"};
    Rcpp::LogicalVector features(12);
    Rcpp::CharacterVector features_names(12);
    for (int i = 0; i < 12; i++) {
        features[i] = transcribe_model_supports(m, (transcribe_feature)i);
        features_names[i] = feature_names[i];
    }
    features.names() = features_names;
    std::string device;
    transcribe_device_t dev = transcribe_model_device(m);
    if (dev != NULL) {
        struct transcribe_device_info info;
        transcribe_device_info_init(&info);
        if (transcribe_device_get_info(dev, &info) == TRANSCRIBE_OK) {
            device = str_or_empty(info.description);
        }
    }
    struct transcribe_timings timings;
    transcribe_timings_init(&timings);
    transcribe_get_timings(x->session, &timings);
    return Rcpp::List::create(
        Rcpp::Named("arch") = str_or_empty(transcribe_model_arch_string(m)),
        Rcpp::Named("variant") = str_or_empty(transcribe_model_variant_string(m)),
        Rcpp::Named("name") = utf8(transcribe_model_meta_val_str(m, "general.name")),
        Rcpp::Named("license") = utf8(transcribe_model_meta_val_str(m, "general.license")),
        Rcpp::Named("backend") = str_or_empty(transcribe_model_backend(m)),
        Rcpp::Named("device") = device,
        Rcpp::Named("sample_rate") = caps.native_sample_rate,
        Rcpp::Named("languages") = languages,
        Rcpp::Named("language_detect") = caps.supports_language_detect,
        Rcpp::Named("translate") = caps.supports_translate,
        Rcpp::Named("translate_languages") = targets,
        Rcpp::Named("streaming") = caps.supports_streaming,
        Rcpp::Named("timestamps") = timestamp_kind_string(caps.max_timestamp_kind),
        Rcpp::Named("max_audio_seconds") = (double)caps.max_audio_ms / 1000.0,
        Rcpp::Named("features") = features,
        Rcpp::Named("load_ms") = timings.load_ms);
}

static Rcpp::List transcribe_collect(struct transcribe_session *s, int status, int n_samples) {
    int n_seg = transcribe_n_segments(s);
    int n_word = transcribe_n_words(s);
    int n_tok = transcribe_n_tokens(s);
    int n_spk = transcribe_n_speaker_segments(s);
    if (n_seg < 0) n_seg = 0;
    if (n_word < 0) n_word = 0;
    if (n_tok < 0) n_tok = 0;
    if (n_spk < 0) n_spk = 0;
    /* segments */
    Rcpp::IntegerVector seg_id(n_seg), seg_speaker(n_seg);
    Rcpp::NumericVector seg_from(n_seg), seg_to(n_seg);
    Rcpp::CharacterVector seg_text(n_seg);
    for (int i = 0; i < n_seg; i++) {
        struct transcribe_segment seg;
        transcribe_segment_init(&seg);
        transcribe_get_segment(s, i, &seg);
        seg_id[i] = i + 1;
        seg_from[i] = (double)seg.t0_ms / 1000.0;
        seg_to[i] = (double)seg.t1_ms / 1000.0;
        seg_text[i] = utf8(seg.text);
        seg_speaker[i] = seg.speaker_id == 0 ? NA_INTEGER : seg.speaker_id;
    }
    /* words */
    Rcpp::IntegerVector word_id(n_word), word_seg(n_word);
    Rcpp::NumericVector word_from(n_word), word_to(n_word);
    Rcpp::CharacterVector word_text(n_word);
    for (int i = 0; i < n_word; i++) {
        struct transcribe_word w;
        transcribe_word_init(&w);
        transcribe_get_word(s, i, &w);
        word_id[i] = i + 1;
        word_seg[i] = w.seg_index + 1;
        word_from[i] = (double)w.t0_ms / 1000.0;
        word_to[i] = (double)w.t1_ms / 1000.0;
        word_text[i] = utf8(w.text);
    }
    /* tokens */
    Rcpp::IntegerVector tok_nr(n_tok), tok_id(n_tok), tok_seg(n_tok), tok_word(n_tok);
    Rcpp::NumericVector tok_p(n_tok), tok_from(n_tok), tok_to(n_tok);
    Rcpp::CharacterVector tok_text(n_tok);
    for (int i = 0; i < n_tok; i++) {
        struct transcribe_token t;
        transcribe_token_init(&t);
        transcribe_get_token(s, i, &t);
        tok_nr[i] = i + 1;
        tok_id[i] = t.id;
        tok_p[i] = std::isnan(t.p) ? NA_REAL : (double)t.p;
        tok_from[i] = (double)t.t0_ms / 1000.0;
        tok_to[i] = (double)t.t1_ms / 1000.0;
        tok_seg[i] = t.seg_index + 1;
        tok_word[i] = t.word_index < 0 ? NA_INTEGER : t.word_index + 1;
        tok_text[i] = utf8(t.text);
    }
    /* speakers */
    Rcpp::IntegerVector spk_id(n_spk);
    Rcpp::NumericVector spk_from(n_spk), spk_to(n_spk), spk_p(n_spk);
    for (int i = 0; i < n_spk; i++) {
        struct transcribe_speaker_segment sp;
        transcribe_speaker_segment_init(&sp);
        transcribe_get_speaker_segment(s, i, &sp);
        spk_id[i] = sp.speaker_id;
        spk_from[i] = (double)sp.t0_ms / 1000.0;
        spk_to[i] = (double)sp.t1_ms / 1000.0;
        spk_p[i] = std::isnan(sp.p) ? NA_REAL : (double)sp.p;
    }
    struct transcribe_timings timings;
    transcribe_timings_init(&timings);
    transcribe_get_timings(s, &timings);

    Rcpp::CharacterVector text(1), raw_text(1);
    text[0] = utf8(transcribe_full_text(s));
    raw_text[0] = utf8(transcribe_raw_text(s));
    std::string language = str_or_empty(transcribe_detected_language(s));
    return Rcpp::List::create(
        Rcpp::Named("text") = text,
        Rcpp::Named("raw_text") = raw_text,
        Rcpp::Named("language") = language.empty() ? Rcpp::CharacterVector::create(NA_STRING) : Rcpp::CharacterVector::create(language),
        Rcpp::Named("status") = std::string(transcribe_status_string(status)),
        Rcpp::Named("truncated") = transcribe_was_truncated(s),
        Rcpp::Named("timestamps") = timestamp_kind_string(transcribe_returned_timestamp_kind(s)),
        Rcpp::Named("segments") = Rcpp::DataFrame::create(
            Rcpp::Named("segment") = seg_id, Rcpp::Named("from") = seg_from, Rcpp::Named("to") = seg_to,
            Rcpp::Named("text") = seg_text, Rcpp::Named("speaker") = seg_speaker,
            Rcpp::Named("stringsAsFactors") = false),
        Rcpp::Named("words") = Rcpp::DataFrame::create(
            Rcpp::Named("word") = word_id, Rcpp::Named("segment") = word_seg, Rcpp::Named("from") = word_from,
            Rcpp::Named("to") = word_to, Rcpp::Named("text") = word_text,
            Rcpp::Named("stringsAsFactors") = false),
        Rcpp::Named("tokens") = Rcpp::DataFrame::create(
            Rcpp::Named("token") = tok_nr, Rcpp::Named("segment") = tok_seg, Rcpp::Named("word") = tok_word,
            Rcpp::Named("token_id") = tok_id, Rcpp::Named("from") = tok_from, Rcpp::Named("to") = tok_to,
            Rcpp::Named("text") = tok_text, Rcpp::Named("p") = tok_p,
            Rcpp::Named("stringsAsFactors") = false),
        Rcpp::Named("speakers") = Rcpp::DataFrame::create(
            Rcpp::Named("speaker") = spk_id, Rcpp::Named("from") = spk_from, Rcpp::Named("to") = spk_to,
            Rcpp::Named("p") = spk_p, Rcpp::Named("stringsAsFactors") = false),
        Rcpp::Named("n_samples") = n_samples,
        Rcpp::Named("duration") = (double)n_samples / 16000.0,
        Rcpp::Named("compute") = Rcpp::NumericVector::create(
            Rcpp::Named("mel_ms") = timings.mel_ms,
            Rcpp::Named("encode_ms") = timings.encode_ms,
            Rcpp::Named("decode_ms") = timings.decode_ms));
}

static Rcpp::List transcribe_run_audio(transcribe_r *x, const std::vector<float> &audio, Rcpp::List params) {
    int verbose = Rcpp::as<int>(params["verbose"]);
    std::string language = Rcpp::as<std::string>(params["language"]);
    std::string target_language = Rcpp::as<std::string>(params["target_language"]);
    std::string prompt = Rcpp::as<std::string>(params["prompt"]);
    std::string prefix = Rcpp::as<std::string>(params["prefix"]);
    std::vector<std::string> vocabulary = Rcpp::as<std::vector<std::string> >(params["vocabulary"]);
    std::vector<const char *> vocabulary_ptr;
    for (size_t i = 0; i < vocabulary.size(); i++) {
        vocabulary_ptr.push_back(vocabulary[i].c_str());
    }
    if (audio.empty()) {
        Rcpp::stop("The audio contains no samples");
    }
    if (audio.size() > (size_t)INT_MAX) {
        Rcpp::stop("The audio is too long");
    }
    struct transcribe_run_params run;
    transcribe_run_params_init(&run);
    run.task = (transcribe_task)Rcpp::as<int>(params["task"]);
    run.timestamps = (transcribe_timestamp_kind)Rcpp::as<int>(params["timestamps"]);
    run.pnc = (enum transcribe_pnc_mode)Rcpp::as<int>(params["pnc"]);
    run.itn = (enum transcribe_itn_mode)Rcpp::as<int>(params["itn"]);
    run.diarize = (enum transcribe_diarize_mode)Rcpp::as<int>(params["diarize"]);
    run.transcript_style = (enum transcribe_transcript_style)Rcpp::as<int>(params["style"]);
    run.keep_special_tags = Rcpp::as<bool>(params["keep_special_tags"]);
    run.spec_k_drafts = Rcpp::as<int>(params["spec_k_drafts"]);
    run.language = language.empty() ? NULL : language.c_str();
    run.target_language = target_language.empty() ? NULL : target_language.c_str();
    run.prompt = prompt.empty() ? NULL : prompt.c_str();
    run.prefix = prefix.empty() ? NULL : prefix.c_str();
    if (!vocabulary_ptr.empty()) {
        run.vocabulary = vocabulary_ptr.data();
        run.n_vocabulary = (int32_t)vocabulary_ptr.size();
    }
    transcribe_log_flush(0);
    bool interrupted = false;
    transcribe_set_abort_callback(x->session, r_cran_compatibility_abort, &interrupted);
    transcribe_reset_timings(x->session);
    transcribe_status status = transcribe_run(x->session, audio.data(), (int)audio.size(), &run);
    transcribe_set_abort_callback(x->session, NULL, NULL);
    if (interrupted) {
        transcribe_log_flush(verbose);
        throw Rcpp::internal::InterruptedException();
    }
    if (status != TRANSCRIBE_OK && status != TRANSCRIBE_ERR_OUTPUT_TRUNCATED &&
        status != TRANSCRIBE_ERR_OUTPUT_REPETITION) {
        transcribe_stop("Transcription failed", status, verbose);
    }
    transcribe_log_flush(verbose);
    return transcribe_collect(x->session, status, (int)audio.size());
}

// [[Rcpp::export]]
Rcpp::List transcribe_file(SEXP model, std::string path, Rcpp::List params) {
    transcribe_r *x = transcribe_get(model);
    std::vector<float> audio;
    std::string error;
    if (!transcribe_cli::load_wav_mono_16k(path, audio, error)) {
        Rcpp::stop(error);
    }
    return transcribe_run_audio(x, audio, params);
}

// [[Rcpp::export]]
Rcpp::List transcribe_samples(SEXP model, Rcpp::NumericVector x, Rcpp::List params) {
    transcribe_r *m = transcribe_get(model);
    std::vector<float> audio(x.begin(), x.end());
    return transcribe_run_audio(m, audio, params);
}

// [[Rcpp::export]]
Rcpp::List transcribe_read_wav_file(std::string path) {
    std::vector<float> audio;
    std::string error;
    if (!transcribe_cli::load_wav_mono_16k(path, audio, error)) {
        Rcpp::stop(error);
    }
    return Rcpp::List::create(
        Rcpp::Named("samples") = Rcpp::NumericVector(audio.begin(), audio.end()),
        Rcpp::Named("sample_rate") = 16000);
}
