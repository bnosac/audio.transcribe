if(!at_home()){
  exit_file("Only run at home as this downloads a model")
}
library(audio.transcribe)
path  <- transcribe_download_model("whisper-tiny", model_dir = tempdir())
expect_false(path$download_failed)
model <- transcribe(path, backend = "cpu")
expect_inherits(model, "transcribe")
expect_equal(model$info$arch, "whisper")

audio <- system.file(package = "audio.transcribe", "samples", "jfk.wav")
trans <- predict(model, newdata = audio)
expect_inherits(trans, "transcribe_transcription")
expect_true(grepl("ask not what your country can do for you", trans$text))
expect_false(trans$truncated)

## numeric audio samples give the same transcription
wav    <- transcribe_read_wav(audio)
trans2 <- predict(model, newdata = wav$samples)
expect_identical(trans$text, trans2$text)

## invalid audio
expect_error(predict(model, newdata = c(NaN, 0.1)))

## Cohere Transcribe 2: punctuation and word timestamps
path  <- transcribe_download_model("cohere-transcribe-2.0", quantization = "Q4_K_M", model_dir = tempdir())
expect_false(path$download_failed)
model <- transcribe(path, backend = "cpu")
expect_inherits(model, "transcribe")
trans <- predict(model, newdata = audio, language = "en", timestamps = "word")
expect_inherits(trans, "transcribe_transcription")
expect_true(grepl("ask not what your country can do for you", tolower(trans$text)))
expect_false(trans$truncated)
expect_equal(trans$timestamps, "word")
expect_true(is.data.frame(trans$words) && nrow(trans$words) > 10)
expect_true(all(trans$words$to >= trans$words$from))
expect_true(max(trans$words$to) <= trans$duration + 0.5)

## Dutch
audio_nl <- system.file(package = "audio.transcribe", "samples", "fleurs-nl.wav")
trans <- predict(model, newdata = audio_nl, language = "nl", timestamps = "word")
expect_true(grepl("japan", tolower(trans$text)) && grepl("keizer", tolower(trans$text)))
expect_false(trans$truncated)
file.remove(path$file_model)

## Voxtral mini 3B on Dutch audio
path  <- transcribe_download_model("voxtral-mini-3b-2507", quantization = "Q4_K_M", model_dir = tempdir())
expect_false(path$download_failed)
model <- transcribe(path, backend = "cpu")
expect_inherits(model, "transcribe")
trans <- predict(model, newdata = audio_nl, language = "nl")
expect_inherits(trans, "transcribe_transcription")
expect_true(grepl("japan", tolower(trans$text)) && grepl("keizer", tolower(trans$text)))
expect_false(trans$truncated)
file.remove(path$file_model)
