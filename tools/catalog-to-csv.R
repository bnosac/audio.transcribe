##
## Build inst/models/models.csv from the catalog/ folder of https://github.com/handy-computer/transcribe.cpp
##   Usage: Rscript tools/catalog-to-csv.R path/to/transcribe.cpp/catalog
## Needs the jsonlite package (only for development, not a package dependency)
##
library(jsonlite)
args    <- commandArgs(trailingOnly = TRUE)
catalog <- if(length(args) > 0) args[1] else "transcribe.cpp/catalog"
files   <- list.files(catalog, pattern = "^[^_].*[.]json$", full.names = TRUE)

supported <- function(x) isTRUE(x$supported)
collapse  <- function(x) paste(unlist(x), collapse = ",")

models <- lapply(files, FUN = function(file){
    j     <- fromJSON(file, simplifyVector = FALSE)
    caps  <- j$capabilities
    dl    <- j$downloads
    if(length(dl) == 0) return(NULL)
    data.frame(
        model        = j$variant,
        family       = j$family,
        role         = if(is.null(j$role)) "asr" else j$role,
        name         = j$display_name,
        params       = as.numeric(j$params),
        license      = j$license$display,
        languages    = collapse(j$languages),
        translate    = supported(caps$translate),
        lang_detect  = supported(caps$lang_detect),
        timestamps   = if(supported(caps$timestamps)) collapse(caps$timestamps$granularities) else "",
        diarize      = supported(caps$diarize),
        streaming    = supported(caps$streaming),
        max_audio_s  = if(is.null(j$max_audio_s)) NA_real_ else as.numeric(j$max_audio_s),
        quantization = sapply(dl, FUN = function(x) x$quant),
        file         = sapply(dl, FUN = function(x) x$filename),
        size_bytes   = sapply(dl, FUN = function(x) as.numeric(x$size_bytes)),
        repo         = j$published_repo,
        stringsAsFactors = FALSE)
})
models <- do.call(rbind, models)
models$url <- sprintf("https://huggingface.co/%s/resolve/main/%s", models$repo, models$file)
models <- models[order(models$role != "asr", models$family, models$model, models$size_bytes), ]
dir.create("inst/models", showWarnings = FALSE, recursive = TRUE)
write.csv(models, file = "inst/models/models.csv", row.names = FALSE, na = "")
cat(sprintf("Wrote %s downloads of %s models\n", nrow(models), length(unique(models$model))))
