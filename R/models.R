#' @title List the pretrained models which can be downloaded
#' @description List the pretrained transcribe.cpp models in GGUF format which are published on Hugging Face
#' at \url{https://huggingface.co/handy-computer}. The list is taken from the model catalog of transcribe.cpp.
#' Each model is available in several quantizations (F32, F16, BF16, Q8_0, Q6_K, Q5_K_M, Q4_K_M), smaller quantizations need less memory and are often faster
#' at the expense of a small loss in accuracy.
#'
#' Note that the models have their own license, which is shown in the \code{license} column.
#' @param role the type of models to list. Defaults to 'asr' (speech recognition), which are the models this package can use.
#' Use \code{NULL} to also list the voice activity detection, language identification, diarization and end-of-turn models.
#' @return a data.frame with columns
#' \itemize{
#' \item{model: the name of the model, to pass on to \code{\link{transcribe_download_model}} or \code{\link{transcribe}}}
#' \item{family: the model family}
#' \item{role: the type of model: asr (speech recognition), vad, langid, diarize or turn}
#' \item{name: the display name of the model}
#' \item{params: the number of parameters}
#' \item{license: the license of the model}
#' \item{languages: the languages the model supports, separated by a comma}
#' \item{translate, lang_detect, diarize, streaming: logicals indicating if the model supports translation, language detection, diarization or streaming}
#' \item{timestamps: the finest granularity of the timestamps the model provides}
#' \item{max_audio_s: the maximum length of the audio in seconds the model can transcribe in one go or \code{NA} if there is no practical limit}
#' \item{quantization: the quantization of the model weights}
#' \item{file: the filename of the model}
#' \item{size_bytes: the size of the file in bytes}
#' \item{repo: the Hugging Face repository}
#' \item{url: the URL where the model can be downloaded}
#' }
#' @export
#' @seealso \code{\link{transcribe_download_model}}
#' @examples
#' x <- transcribe_models()
#' head(x)
#' unique(x$model)
#' subset(x, quantization == "Q8_0")
#' subset(x, grepl("nl", languages) & quantization == "Q8_0")
transcribe_models <- function(role = "asr"){
    x <- utils::read.csv(system.file(package = "audio.transcribe", "models", "models.csv"),
                         stringsAsFactors = FALSE, na.strings = "", colClasses = c(languages = "character", timestamps = "character"))
    x$languages[is.na(x$languages)]   <- ""
    x$timestamps[is.na(x$timestamps)] <- ""
    if(!is.null(role)){
        x <- x[x$role %in% role, ]
    }
    rownames(x) <- NULL
    x
}

#' @title Download a pretrained transcribe.cpp model
#' @description Download a pretrained model in GGUF format from \url{https://huggingface.co/handy-computer}.
#' See \code{\link{transcribe_models}} for the list of available models and quantizations.
#'
#' Note that the models have their own license, which is shown in \code{\link{transcribe_models}}.
#' @param x the name of the model, e.g. 'whisper-tiny', 'moonshine-tiny', 'whisper-large-v3-turbo', 'parakeet-tdt-0.6b-v3', 'cohere-transcribe-2.0-nano', 'qwen3-asr-0.6b', ...
#' @param quantization the quantization of the model, e.g. 'Q8_0', 'Q4_K_M', 'F16', 'F32'. Defaults to 'Q8_0'.
#' If the model is not available in that quantization, the smallest file is downloaded.
#' @param model_dir a path where the model will be downloaded to. Defaults to the environment variable \code{TRANSCRIBE_MODEL_DIR} and if that is not set, the current working directory
#' @param overwrite logical indicating to overwrite the file if the file was already downloaded. Defaults to \code{FALSE}.
#' @param ... not used
#' @return A data.frame with 1 row and the following columns:
#' \itemize{
#'  \item{model: The model as provided by the input parameter \code{x}}
#'  \item{quantization: The quantization of the model}
#'  \item{file_model: The path to the file on disk where the model was downloaded to}
#'  \item{url: The URL where the model was downloaded from}
#'  \item{download_failed: logical indicating if the download has failed or not due to internet connectivity issues}
#'  \item{download_message: A character string with the error message in case the downloading of the model failed}
#' }
#' @export
#' @seealso \code{\link{transcribe}}, \code{\link{transcribe_models}}
#' @examples
#' path <- transcribe_download_model("whisper-tiny", model_dir = tempdir())
#' path
#' ## the file is not downloaded again if it already exists
#' path <- transcribe_download_model("whisper-tiny", model_dir = tempdir())
#'
#' ## cleanup
#' file.remove(path$file_model)
transcribe_download_model <- function(x = "whisper-tiny",
                                      quantization = "Q8_0",
                                      model_dir = Sys.getenv("TRANSCRIBE_MODEL_DIR", unset = getwd()),
                                      overwrite = FALSE,
                                      ...){
    stopifnot(is.character(x), length(x) == 1)
    models    <- transcribe_models(role = NULL)
    available <- models[models$model == x, ]
    if(nrow(available) == 0){
        stop(sprintf("Unknown model '%s', see transcribe_models() for the list of available models", x))
    }
    info <- available[available$quantization == quantization, ]
    if(nrow(info) == 0){
        info <- available[which.min(available$size_bytes), ]
        message(sprintf("Model '%s' is not available in quantization %s, downloading %s (available: %s)",
                        x, quantization, info$quantization, paste(available$quantization, collapse = ", ")))
    }
    info <- info[1, ]
    if(nchar(model_dir) == 0){
        model_dir <- getwd()
    }
    if(!dir.exists(model_dir)){
        dir.create(model_dir, recursive = TRUE)
    }
    to <- file.path(model_dir, info$file)
    download_failed  <- FALSE
    download_message <- "OK"
    if(overwrite || !file.exists(to)){
        message(sprintf("Downloading %s (%.0f MB) from %s", info$file, info$size_bytes / 1e6, info$url))
        timeout <- getOption("timeout")
        on.exit(options(timeout = timeout))
        options(timeout = max(timeout, 3600))
        partial <- paste0(to, ".part")
        dl <- suppressWarnings(try(
            utils::download.file(url = info$url, destfile = partial, mode = "wb"),
            silent = TRUE))
        if(inherits(dl, "try-error")){
            download_failed  <- TRUE
            download_message <- as.character(dl)
        }else if(inherits(dl, "integer") && dl != 0){
            download_failed  <- TRUE
            download_message <- "Download failed. Please check internet connectivity"
        }else if(file.exists(partial) && file.size(partial) != info$size_bytes){
            download_failed  <- TRUE
            download_message <- sprintf("Download incomplete: got %s bytes instead of %s", file.size(partial), info$size_bytes)
        }
        if(download_failed){
            if(file.exists(partial)) file.remove(partial)
            message("Something went wrong")
            message(download_message)
        }else{
            file.rename(partial, to)
            message(sprintf("Downloading finished, model stored at '%s'", to))
        }
    }
    out <- data.frame(model = x,
                      quantization = info$quantization,
                      file_model = to,
                      url = info$url,
                      download_failed = download_failed,
                      download_message = download_message,
                      stringsAsFactors = FALSE)
    class(out) <- c("transcribe_download", "data.frame")
    out
}
