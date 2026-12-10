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
