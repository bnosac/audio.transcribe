/*
 * R package audio.transcribe
 *
 * R specific adaptations of the transcribe.cpp API, used in src/rcpp_transcribe.cpp
 * Implemented in src/r-cran-compatibility/r-cran-compatibility-transcribe.cpp
 */
#ifndef R_CRAN_COMPATIBILITY_TRANSCRIBE_H
#define R_CRAN_COMPATIBILITY_TRANSCRIBE_H

/*
 * Send the log messages of transcribe.cpp (and ggml) to the message buffer of r-cran-compatibility.h,
 * which r_cran_compatibility_flush shows on the R console. Call this before each call into transcribe.cpp.
 */
void r_cran_compatibility_transcribe_log_init();

/*
 * Abort callback for transcribe_set_abort_callback: allows to interrupt a transcription with CTRL+C / ESC in R.
 * user_data is a bool * which is set to true if the user interrupted.
 */
bool r_cran_compatibility_transcribe_interrupt(void *user_data);

#endif /* R_CRAN_COMPATIBILITY_TRANSCRIBE_H */
