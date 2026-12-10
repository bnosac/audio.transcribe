/*
 * R package audio.transcribe
 *
 * Implementation of the functions of r-cran-compatibility-transcribe.h
 *  - the log messages of transcribe.cpp (and ggml) go to the message buffer of r-cran-compatibility.h
 *  - CTRL+C / ESC in R interrupts a transcription
 */
#include <R.h>
#include <Rinternals.h>
#include <R_ext/Utils.h>
#include <cstring>
#include "transcribe.h"
#define R_CRAN_COMPATIBILITY_DECLARATIONS_ONLY
#include "r-cran-compatibility.h"
#include "r-cran-compatibility-transcribe.h"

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
