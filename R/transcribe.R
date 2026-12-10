#' @title Automatic Speech Recognition using transcribe.cpp
#' @description Load a speech-to-text model in GGUF format with transcribe.cpp.
#' The model family (Whisper, Parakeet, Canary, Cohere, Qwen3-ASR, Voxtral, Granite, Moonshine, ...) is detected from the file.
#' Pretrained models can be downloaded with \code{\link{transcribe_download_model}}, \code{\link{transcribe_models}} lists them.
#' @param x the path to a model in GGUF format (or a whisper.cpp \code{ggml-*.bin} Whisper model),
#' an object returned by \code{\link{transcribe_download_model}} or the name of a model
#' which will be downloaded with \code{\link{transcribe_download_model}} (see \code{\link{transcribe_models}})
#' @param backend where to run the model: one of 'auto', 'cpu', 'cuda', 'vulkan' or 'metal'.
#' Defaults to 'auto' which uses a GPU if one is available (a discrete GPU first, then an integrated GPU) and the CPU otherwise.
#' A GPU backend can only be used if the package was installed with support for it, see the README.
#' @param device optional integer with the device to use as shown in \code{\link{transcribe_devices}}. Defaults to \code{NULL} which lets the backend pick a device.
#' @param threads the number of CPU threads to use. Defaults to 0 meaning that transcribe.cpp picks a sensible number of threads.
#' @param kv_type the data type of the key/values in the attention: 'auto', 'f32' or 'f16'. Defaults to 'auto' (f16 for quantized models, f32 otherwise)
#' @param n_ctx optionally lower the context window of the decoder (in tokens) for models with a decoder to save memory. Defaults to 0, the model maximum.
#' @param mmap logical indicating to memory-map the model file (only on CPU and Metal). Defaults to \code{TRUE}. Set to \code{FALSE} to copy the weights in memory.
#' @param verbose logical indicating to show the informational messages, warnings and errors of transcribe.cpp on the console. Defaults to \code{FALSE}.
#' Errors are always added to the R error message, also if \code{verbose} is \code{FALSE}.
#' @param ... further arguments passed on to \code{\link{transcribe_download_model}} in case \code{x} is the name of a model, e.g. \code{quantization} or \code{model_dir}
#' @return an object of class \code{transcribe} which is a list with elements
#' \itemize{
#' \item{file: the path to the model}
#' \item{model: an external pointer to the loaded model}
#' \item{info: a list with information on the model: the architecture, the variant, the backend and device it runs on,
#' the supported languages, the finest timestamps it can produce, whether it can translate or do language detection and which optional features it supports}
#' }
#' @export
#' @seealso \code{\link{predict.transcribe}}, \code{\link{transcribe_download_model}}, \code{\link{transcribe_models}}, \code{\link{transcribe_devices}}
#' @examples
#' path <- transcribe_download_model("whisper-tiny", model_dir = tempdir())
#' model <- transcribe(path, backend = "cpu", threads = 1)
#' model
#' model$info$languages
#'
#' ## A GPU if the package was installed with support for one, otherwise the CPU
#' model <- transcribe(path, backend = "auto", threads = 1)
#' model$info$backend
#'
#' ## By name: downloads the model to model_dir if it is not there yet
#' model <- transcribe("whisper-tiny", model_dir = tempdir(), threads = 1)
#'
#' ## cleanup
#' file.remove(path$file_model)
transcribe <- function(x = "whisper-tiny",
                       backend = c("auto", "cpu", "cuda", "vulkan", "metal"),
                       device = NULL,
                       threads = 0L,
                       kv_type = c("auto", "f32", "f16"),
                       n_ctx = 0L,
                       mmap = TRUE,
                       verbose = FALSE,
                       ...){
    backend <- match.arg(backend)
    kv_type <- match.arg(kv_type)
    stopifnot(is.logical(verbose), length(verbose) == 1, !is.na(verbose))
    if(inherits(x, "transcribe_download")){
        x <- x$file_model
    }
    stopifnot(is.character(x), length(x) == 1)
    if(!file.exists(x)){
        dl <- transcribe_download_model(x, ...)
        if(dl$download_failed){
            stop(sprintf("Download of model '%s' failed: %s", x, dl$download_message))
        }
        x <- dl$file_model
    }
    x <- normalizePath(path.expand(x), winslash = "/", mustWork = TRUE)
    backend_code <- c(auto = 0L, cpu = 1L, metal = 2L, vulkan = 3L, cuda = 5L)[[backend]]
    model <- transcribe_load_model(x,
                                   backend = backend_code,
                                   device = if(is.null(device)) -1L else as.integer(device),
                                   no_mmap = !isTRUE(mmap),
                                   threads = as.integer(threads),
                                   kv_type = c(auto = 0L, f32 = 1L, f16 = 2L)[[kv_type]],
                                   n_ctx = as.integer(n_ctx),
                                   verbose = if(verbose) 2L else 0L)
    out <- list(file = x, model = model, info = transcribe_model_information(model))
    class(out) <- "transcribe"
    out
}

#' @export
print.transcribe <- function(x, ...){
    info <- x$info
    cat("transcribe.cpp speech-to-text model", sep = "\n")
    cat(sprintf("  - file: %s", x$file), sep = "\n")
    if(nchar(info$name) > 0){
        cat(sprintf("  - name: %s", info$name), sep = "\n")
    }
    cat(sprintf("  - architecture: %s (variant: %s)", info$arch, info$variant), sep = "\n")
    cat(sprintf("  - backend: %s%s", info$backend, ifelse(nchar(info$device) > 0, sprintf(" (%s)", info$device), "")), sep = "\n")
    if(length(info$languages) > 0){
        cat(sprintf("  - languages: %s", paste(info$languages, collapse = ", ")), sep = "\n")
    }
    cat(sprintf("  - timestamps: %s, translate: %s, language detection: %s",
                info$timestamps, info$translate, info$language_detect), sep = "\n")
    features <- names(info$features)[info$features]
    if(length(features) > 0){
        cat(sprintf("  - features: %s", paste(features, collapse = ", ")), sep = "\n")
    }
    if(info$max_audio_seconds > 0){
        cat(sprintf("  - maximum audio length: %s seconds", info$max_audio_seconds), sep = "\n")
    }
    invisible(x)
}

#' @title Transcribe audio files using a transcribe.cpp model
#' @description Automatic Speech Recognition of 16 kHz audio using a model loaded with \code{\link{transcribe}}.
#' Long audio is handled by the model family itself (e.g. chunked internally by Whisper and Parakeet).
#' Models with an LLM-style decoder have a maximum audio length (see the \code{info$max_audio_seconds} element of the model),
#' split longer audio yourself, e.g. at pauses found with a voice activity detector.
#'
#' Press CTRL+C / ESC to interrupt a running transcription.
#' @param object a \code{transcribe} object as returned by \code{\link{transcribe}}
#' @param newdata either the path to a 16 kHz WAV file (stereo is averaged to mono)
#' or a numeric vector with mono audio samples in the range [-1, 1] at a sample rate of 16 kHz
#' @param language the language of the audio as a short code (e.g. 'en', 'fr', 'nl'). Defaults to \code{NULL} which lets the model detect the language,
#' if the model supports this. 'auto' is the same as \code{NULL}.
#' @param task either 'transcribe', 'translate' or 'instruct'. Translation is only possible with models which support this, use \code{target_language} to indicate the language to translate to.
#' With 'instruct', \code{prompt} is the instruction for the model (only for models which support this).
#' @param timestamps the granularity of the timestamps: 'auto' (the finest the model can produce), 'none', 'segment', 'word' or 'token'.
#' @param punctuation logical indicating to add punctuation and capitalization. Defaults to \code{NA} which uses the model default. Only used by models which have such an option.
#' @param itn logical indicating to apply inverse text normalisation ('twenty twenty four' becomes '2024'). Defaults to \code{NA} which uses the model default. Only used by models which have such an option.
#' @param diarize logical indicating to attribute the text to speakers. Defaults to \code{NA} which uses the model default (no diarization). Only used by models which support this.
#' @param style either 'default', 'verbatim' (keep fillers, repetitions and false starts) or 'clean' (remove these). Only used by models which support this.
#' @param prompt a character string with context for the transcription (e.g. a description of the topic) or the instruction if \code{task} is 'instruct'. Only used by models which support this.
#' @param vocabulary a character vector of custom terms (e.g. names of people or products) in order of priority. Only used by models which support this.
#' @param prefix a character string with transcript text the model should continue from. Only used by models which support this.
#' @param target_language the language to translate to if \code{task} is 'translate'
#' @param keep_special_tags logical indicating to keep special tags (e.g. language or emotion tags) in the text. Defaults to \code{FALSE}.
#' @param spec_k_drafts integer with the number of tokens to draft in speculative decoding (only for models which support this). Defaults to -1 meaning the model default. 0 disables it.
#' @param verbose logical indicating to show the informational messages, warnings and errors of transcribe.cpp on the console. Defaults to \code{FALSE}.
#' Errors are always added to the R error message, also if \code{verbose} is \code{FALSE}.
#' @param ... not used
#' @return an object of class \code{transcribe_transcription} which is a list with elements
#' \itemize{
#' \item{text: the transcription}
#' \item{raw_text: the transcription as emitted by the model, before removing special tags or speaker markers}
#' \item{language: the detected language or \code{NA} if the model does not report it or if \code{language} was provided}
#' \item{status: 'OK' or the reason why the transcription is incomplete}
#' \item{truncated: logical indicating if the transcription is incomplete because the model reached its maximum output length or started repeating itself}
#' \item{timestamps: the granularity of the timestamps which were returned}
#' \item{segments: a data.frame with columns segment, from, to (in seconds), text and speaker (speaker is only available if diarization was done)}
#' \item{words: a data.frame with columns word, segment, from, to (in seconds) and text. Only for models which return word timestamps.}
#' \item{tokens: a data.frame with columns token, segment, word, token_id, from, to (in seconds), text and p (the probability of the token if the model provides it)}
#' \item{speakers: a data.frame with columns speaker, from, to (in seconds) and p indicating who spoke when, if diarization was done}
#' \item{n_samples: the number of audio samples}
#' \item{duration: the duration of the audio in seconds}
#' \item{compute: the time spent in milliseconds on computing the mel spectrogram, the encoder and the decoder}
#' \item{timing: a list with elements start, end and duration indicating how long the transcription took}
#' }
#' @export
#' @seealso \code{\link{transcribe}}
#' @examples
#' path <- transcribe_download_model("whisper-tiny", model_dir = tempdir())
#' model <- transcribe(path, threads = 1)
#' audio <- system.file(package = "audio.transcribe", "samples", "jfk.wav")
#' trans <- predict(model, newdata = audio)
#' trans
#' trans$segments
#' trans$tokens
#'
#' trans <- predict(model, newdata = audio, language = "en", timestamps = "segment")
#' trans$segments
#'
#' ## Audio as a numeric vector of 16 kHz samples
#' x     <- transcribe_read_wav(audio)
#' trans <- predict(model, newdata = x$samples)
#' trans$text
#'
#' ## If you have audio which is not 16 kHz WAV,
#' ## consider using R package av to convert it to the desired format
#' if(require(av)){
#'   mp3 <- file.path(tempdir(), "jfk.mp3")
#'   wav <- file.path(tempdir(), "jfk-16khz.wav")
#'   av_audio_convert(audio, output = mp3, verbose = FALSE)
#'   av_audio_convert(mp3, output = wav, format = "wav",
#'                    channels = 1, sample_rate = 16000, verbose = FALSE)
#'   trans <- predict(model, newdata = wav)
#'   trans$text
#'   file.remove(mp3, wav)
#' }
#'
#' file.remove(path$file_model)
#'
#' ##
#' ## Dutch audio with other model families
#' ##
#' audio <- system.file(package = "audio.transcribe", "samples", "fleurs-nl.wav")
#'
#' ## Whisper small: segment timestamps
#' dl    <- transcribe_download_model("whisper-small", quantization = "Q4_K_M", model_dir = tempdir())
#' model <- transcribe(dl, threads = 1)
#' trans <- predict(model, newdata = audio, language = "nl")
#' trans$text
#' trans$segments
#' file.remove(dl$file_model)
#'
#' ## NVIDIA Parakeet TDT v3: 25 European languages, token timestamps
#' dl    <- transcribe_download_model("parakeet-tdt-0.6b-v3", quantization = "Q4_K_M", model_dir = tempdir())
#' model <- transcribe(dl, threads = 1)
#' trans <- predict(model, newdata = audio)
#' trans$text
#' head(trans$tokens)
#' file.remove(dl$file_model)
#'
#' ## Cohere Transcribe 2 nano: punctuation and word timestamps
#' dl    <- transcribe_download_model("cohere-transcribe-2.0-nano", quantization = "Q4_K_M", model_dir = tempdir())
#' model <- transcribe(dl, threads = 1)
#' trans <- predict(model, newdata = audio, language = "nl", timestamps = "word")
#' trans$text
#' trans$words
#' file.remove(dl$file_model)
#'
#' ## Qwen3-ASR: 30 languages, LLM-style decoder
#' dl    <- transcribe_download_model("qwen3-asr-0.6b", quantization = "Q4_K_M", model_dir = tempdir())
#' model <- transcribe(dl, threads = 1)
#' trans <- predict(model, newdata = audio, language = "nl")
#' trans$text
#' file.remove(dl$file_model)
predict.transcribe <- function(object, newdata,
                               language = NULL,
                               task = c("transcribe", "translate", "instruct"),
                               timestamps = c("auto", "none", "segment", "word", "token"),
                               punctuation = NA,
                               itn = NA,
                               diarize = NA,
                               style = c("default", "verbatim", "clean"),
                               prompt = NULL,
                               vocabulary = character(),
                               prefix = NULL,
                               target_language = NULL,
                               keep_special_tags = FALSE,
                               spec_k_drafts = -1L,
                               verbose = FALSE,
                               ...){
    stopifnot(inherits(object, "transcribe"))
    stopifnot(is.logical(verbose), length(verbose) == 1, !is.na(verbose))
    task       <- match.arg(task)
    timestamps <- match.arg(timestamps)
    style      <- match.arg(style)
    toggle <- function(x){
        stopifnot(length(x) == 1, is.logical(x))
        if(is.na(x)) 0L else if(isTRUE(x)) 2L else 1L
    }
    txt <- function(x){
        if(is.null(x) || length(x) == 0 || is.na(x[1])) "" else as.character(x[1])
    }
    language <- txt(language)
    if(tolower(language) == "auto"){
        language <- ""
    }
    params <- list(
        language = language,
        task = c(transcribe = 0L, translate = 1L, instruct = 2L)[[task]],
        timestamps = c(none = 0L, auto = 1L, segment = 2L, word = 3L, token = 4L)[[timestamps]],
        pnc = toggle(punctuation),
        itn = toggle(itn),
        diarize = toggle(diarize),
        style = c(default = 0L, verbatim = 1L, clean = 2L)[[style]],
        prompt = txt(prompt),
        vocabulary = as.character(vocabulary[!is.na(vocabulary) & nchar(vocabulary) > 0]),
        prefix = txt(prefix),
        target_language = txt(target_language),
        keep_special_tags = isTRUE(keep_special_tags),
        spec_k_drafts = as.integer(spec_k_drafts),
        verbose = if(verbose) 2L else 0L)
    start <- Sys.time()
    if(is.character(newdata)){
        stopifnot(length(newdata) == 1, file.exists(newdata))
        out <- transcribe_file(object$model, path = normalizePath(path.expand(newdata), winslash = "/"), params = params)
        out$file <- newdata
    }else if(is.numeric(newdata)){
        out <- transcribe_samples(object$model, x = newdata, params = params)
    }else{
        stop("newdata should be the path to a 16 kHz WAV file or a numeric vector of 16 kHz audio samples")
    }
    end <- Sys.time()
    out$timing <- list(start = start, end = end, duration = difftime(end, start, units = "secs"))
    class(out) <- "transcribe_transcription"
    out
}

#' @export
print.transcribe_transcription <- function(x, ...){
    cat(sprintf("transcribe.cpp transcription of %.1f seconds of audio (took %.2f seconds)",
                x$duration, as.numeric(x$timing$duration, units = "secs")), sep = "\n")
    if(!is.na(x$language)){
        cat(sprintf("Detected language: %s", x$language), sep = "\n")
    }
    if(isTRUE(x$truncated)){
        cat(sprintf("Warning: the transcription is incomplete: %s", x$status), sep = "\n")
    }
    cat(strwrap(x$text), sep = "\n")
    invisible(x)
}

#' @title Read a 16 kHz WAV file
#' @description Read a 16 kHz WAV file (PCM 8/16/24/32-bit, float or A-law/mu-law) as mono audio samples in the range [-1, 1].
#' Audio with more than 1 channel is averaged to mono.
#' @param path the path to the WAV file
#' @return a list with elements samples (a numeric vector) and sample_rate
#' @export
#' @examples
#' audio <- system.file(package = "audio.transcribe", "samples", "jfk.wav")
#' x <- transcribe_read_wav(audio)
#' str(x)
transcribe_read_wav <- function(path){
    stopifnot(length(path) == 1, file.exists(path))
    transcribe_read_wav_file(normalizePath(path.expand(path), winslash = "/"))
}

#' @title List the compute devices transcribe.cpp can use
#' @description List the compute devices (CPU, CUDA, Vulkan or Metal GPU's) which are available to run models on.
#' GPU devices are only shown if the package was installed with support for the CUDA, Vulkan or Metal backend.
#' @return a data.frame with columns device (the index to pass to the \code{device} argument of \code{\link{transcribe}}),
#' name, description, kind (cpu, cuda, vulkan, metal, accel), type (cpu, gpu, igpu, accel), memory_total and memory_free (in bytes),
#' device_id and device_uuid
#' @export
#' @examples
#' transcribe_devices()
transcribe_devices <- function(){
    transcribe_device_list(verbose = 0L)
}

#' @title Get the version of transcribe.cpp
#' @description Get the version of transcribe.cpp the package was built with
#' @return a list with elements version and commit
#' @export
#' @examples
#' transcribe_version()
transcribe_version <- function(){
    transcribe_version_info()
}
