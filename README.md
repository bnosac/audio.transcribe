# audio.transcribe

**Offline speech-to-text in R**, using [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).

This repository contains an R package which is an Rcpp wrapper around the transcribe.cpp library.

<img src="tools/logo-audio-transcribe-x100.png" align="left" alt="audio.transcribe logo" style="margin-right: 15px"/>

- :microphone: Transcribe 16 kHz WAV files or numeric audio vectors, fully offline
- :books: One package for many model families in GGUF format: **Whisper**, **NVIDIA Parakeet / Canary / Nemotron**, **Cohere Transcribe**, **Qwen3-ASR**, **Voxtral**, **Granite Speech**, **Moonshine**, **SenseVoice**, **GigaAM**, **MedASR**, ... (85 models, see `transcribe_models()`)
- :clock3: Segment, word or token timestamps, language detection, translation and speaker attribution, depending on the model
- :zap: Runs on the CPU and on the GPU with **CUDA** (NVIDIA, Linux), **Vulkan** (NVIDIA / AMD / Intel, Linux and Windows) or **Metal** (Apple Silicon)

<br clear="left"/>

For the Whisper-only R package based on whisper.cpp, see [audio.whisper](https://github.com/bnosac/audio.whisper). For a dependency-free alternative with a few NeMo and Cohere models, see [audio.tstt](https://github.com/bnosac/audio.tstt).

## Installation

For the *development* version of this package:

```r
# install from GitHub
remotes::install_github("bnosac/audio.transcribe")
# install from r-universe
install.packages("audio.transcribe", repos = c("https://bnosac.r-universe.dev", "https://cloud.r-project.org"))
```

The package compiles transcribe.cpp with **cmake**, which needs to be installed (`apt install cmake`, `brew install cmake`, on Windows cmake comes with [Rtools](https://cran.r-project.org/bin/windows/Rtools/)). Compilation takes a few minutes.

### GPU support

By default the package is built for the CPU only (and Metal on Apple Silicon). To run models on a GPU, set one of these environment variables **before** installing the package:

| Backend | Environment variable | Platforms | Requirements |
|---------|----------------------|-----------|--------------|
| CUDA    | `TRANSCRIBE_CUDA=1`   | Linux     | NVIDIA GPU, the [CUDA toolkit](https://developer.nvidia.com/cuda-downloads) (`nvcc` on the PATH) |
| Vulkan  | `TRANSCRIBE_VULKAN=1` | Linux, Windows | the [Vulkan SDK](https://vulkan.lunarg.com/) (headers, loader and `glslc`). On Ubuntu: `apt install libvulkan-dev glslc spirv-headers` |
| Metal   | on by default on Apple Silicon, `TRANSCRIBE_METAL=0` to disable | macOS | |

```r
Sys.setenv(TRANSCRIBE_VULKAN = "1")
remotes::install_github("bnosac/audio.transcribe", force = TRUE)

Sys.setenv(TRANSCRIBE_CUDA = "1")
remotes::install_github("bnosac/audio.transcribe", force = TRUE)
```

- CUDA and Vulkan can be enabled together.
- CUDA is not available on Windows as `nvcc` requires the MSVC compiler while R uses Rtools (MinGW). Use Vulkan for NVIDIA GPU's on Windows, or use CUDA from WSL.
- Other options: `TRANSCRIBE_CMAKE_FLAGS` passes extra flags to cmake (e.g. `-DGGML_NATIVE=OFF` to build for a generic CPU instead of the CPU of your machine, or `-DCMAKE_CUDA_ARCHITECTURES=89`), `TRANSCRIBE_JOBS` sets the number of parallel compilation jobs (default 4).

Check which devices can be used with `transcribe_devices()`.

## Models

Give `transcribe` the name of a pretrained model and the model is downloaded in GGUF format from [huggingface.co/handy-computer](https://huggingface.co/handy-computer). `transcribe_models()` lists the 85 speech-to-text models and their quantizations (F32, F16, Q8_0, Q6_K, Q5_K_M, Q4_K_M), languages, capabilities, size and license.

```r
library(audio.transcribe)
models <- transcribe_models()
subset(models, quantization == "Q8_0", select = c("model", "languages", "timestamps", "translate", "size_bytes", "license"))
```

A few models to start with

| Model                        | Languages             | Timestamps | Size (Q8_0) | License |
|------------------------------|-----------------------|------------|------------:|---------|
| `whisper-tiny`               | 99 languages          | segment    | 46 MB       | Apache-2.0 |
| `whisper-large-v3-turbo`     | 100 languages         | segment    | 886 MB      | MIT |
| `parakeet-tdt_ctc-110m`      | English               | token      | 135 MB      | CC-BY-4.0 |
| `parakeet-tdt-0.6b-v3`       | 25 European languages | token      | 740 MB      | CC-BY-4.0 |
| `cohere-transcribe-2.0-nano` | 14 languages          | word       | 528 MB      | Apache-2.0 |
| `cohere-transcribe-2.0`      | 14 languages          | word       | 2352 MB     | Apache-2.0 |
| `qwen3-asr-0.6b`             | 30 languages          | none       | 850 MB      | Apache-2.0 |

Note that the models have their own license. Most are MIT, Apache-2.0 or CC-BY-4.0, but some have a non-commercial or a custom license (e.g. the Moonshine models). Check the `license` column of `transcribe_models()`.

```r
model <- transcribe("whisper-tiny")
model <- transcribe("parakeet-tdt-0.6b-v3", quantization = "Q4_K_M")
model <- transcribe("whisper-large-v3-turbo", backend = "vulkan")
model <- transcribe("whisper-large-v3-turbo", backend = "cuda")

## or download the model first and give its path
path  <- transcribe_download_model("whisper-tiny", model_dir = getwd())
model <- transcribe(path, backend = "cpu", threads = 4)
```

Set the environment variable `TRANSCRIBE_MODEL_DIR` to download the models to a fixed folder.

## Example

```r
library(audio.transcribe)
model <- transcribe("parakeet-tdt_ctc-110m")
model
```

```
transcribe.cpp speech-to-text model
  - file: D:/Work/RForgeBNOSAC/BNOSAC/audio.transcribe/dev/readme/parakeet-tdt_ctc-110m-Q8_0.gguf
  - name: Parakeet TDT-CTC 110M
  - architecture: parakeet (variant: tdt_ctc-110m)
  - backend: CPU (13th Gen Intel(R) Core(TM) i9-13900HX)
  - languages: en
  - timestamps: token, translate: FALSE, language detection: FALSE
  - features: cancellation, vocabulary
```

```r
audio <- system.file(package = "audio.transcribe", "samples", "jfk.wav")
trans <- predict(model, newdata = audio)
trans
```

```
transcribe.cpp transcription of 11.0 seconds of audio (took 0.22 seconds)
And so my fellow Americans, ask not what your country can do for you.
Ask what you can do for your country.
```

Depending on the model you get segment, word or token timestamps (in seconds)

```r
head(trans$words)
```

```
  word segment from   to       text
1    1       1 0.48 0.72        And
2    2       1 0.80 0.96         so
3    3       1 1.12 1.20         my
4    4       1 1.36 1.60     fellow
5    5       1 1.84 3.44 Americans,
6    6       1 3.60 3.76        ask
```

```r
head(trans$tokens)
```

```
  token segment word token_id from   to text         p
1     1       1    1      121 0.48 0.72  And 0.9777416
2     2       1    2      124 0.80 0.96   so 0.9985218
3     3       1    3      178 1.12 1.20   my 0.8742233
4     4       1    4      269 1.36 1.52   fe 0.9920292
5     5       1    4      745 1.52 1.60 llow 0.9998477
6     6       1    5       65 1.84 1.92    A 0.9937488
```

### Multilingual transcription with Cohere Transcribe 2

[Cohere Transcribe 2](https://huggingface.co/CohereLabs/cohere-transcribe-2.0-nano) transcribes 14 languages (en, fr, de, it, es, pt, el, nl, pl, zh, ja, ko, vi, ar) with punctuation and word timestamps.
It comes in 2 sizes: `cohere-transcribe-2.0-nano` (528 MB in Q8_0) and `cohere-transcribe-2.0` (2.4 GB in Q8_0), both Apache-2.0 licensed.

```r
library(audio.transcribe)
model <- transcribe("cohere-transcribe-2.0-nano")
model
```

```
transcribe.cpp speech-to-text model
  - file: D:/Work/RForgeBNOSAC/BNOSAC/audio.transcribe/dev/readme/cohere-transcribe-2.0-nano-Q8_0.gguf
  - name: Cohere Transcribe 2.0 nano
  - architecture: cohere_v2 (variant: cohere-transcribe-2.0-nano)
  - backend: CPU (13th Gen Intel(R) Core(TM) i9-13900HX)
  - languages: en, fr, de, it, es, pt, el, nl, pl, zh, ja, ko, vi, ar
  - timestamps: word, translate: FALSE, language detection: TRUE
  - features: long_form, cancellation, style
```

French audio from the [FLEURS](https://huggingface.co/datasets/google/fleurs) dataset (CC-BY-4.0)

```r
download.file("https://github.com/handy-computer/transcribe.cpp/raw/main/samples/fleurs-fr.wav",
              destfile = "fleurs-fr.wav", mode = "wb")
trans <- predict(model, newdata = "fleurs-fr.wav", language = "fr")
trans
```

```
transcribe.cpp transcription of 10.2 seconds of audio (took 0.81 seconds)
L'accident a eu lieu en terrain montagneux, et il semblerait que cela
ait été causé par un incendie malveillant.
```

```r
head(trans$words, 5)
```

```
  word segment from   to       text
1    1       1 2.17 2.78 L'accident
2    2       1 2.93 3.00          a
3    3       1 3.01 3.15         eu
4    4       1 3.15 3.40       lieu
5    5       1 3.51 3.62         en
```

Dutch audio with the larger `cohere-transcribe-2.0` model (2.4 GB in Q8_0). The audio is a clip from [FLEURS](https://huggingface.co/datasets/google/fleurs) (CC-BY-4.0) which is part of the package.

```r
model <- transcribe("cohere-transcribe-2.0")
audio <- system.file(package = "audio.transcribe", "samples", "fleurs-nl.wav")
trans <- predict(model, newdata = audio, language = "nl")
trans
```

```
transcribe.cpp transcription of 14.6 seconds of audio (took 3.80 seconds)
De eerste kerstbloesemfeesten van Japan werden georganiseerd door de
keizer en waren alleen bedoeld voor hemzelf en andere aristocraten aan
het keizerlijke hof.
```

The reference transcription in FLEURS is: *De eerste kersenbloesemfeesten van Japan werden georganiseerd door de keizer en waren alleen bedoeld voor hemzelf en andere aristocraten aan het keizerlijk hof.*

```r
head(trans$words, 8)
```

```
  word segment from   to                text
1    1       1 2.79 2.88                  De
2    2       1 2.88 3.27              eerste
3    3       1 3.34 4.73 kerstbloesemfeesten
4    4       1 4.73 4.88                 van
5    5       1 4.88 5.30               Japan
6    6       1 5.30 5.60              werden
7    7       1 5.60 6.37       georganiseerd
8    8       1 6.38 6.48                door
```

Without `language`, the model works out the language itself. With `style = "clean"`, fillers, repetitions and false starts are removed from the transcription, `style = "verbatim"` (the default) keeps them.

```r
trans <- predict(model, newdata = "fleurs-fr.wav")
trans
```

```
transcribe.cpp transcription of 10.2 seconds of audio (took 2.63 seconds)
L'accident a eu lieu en terrain montagneux, et il semblerait que cela
ait été causé par un incendie malveillant.
```

```r
trans <- predict(model, newdata = "fleurs-fr.wav", language = "fr", style = "clean")
```

### Other options

Other options of `predict` (which ones are used depends on the model, see the `features` of the model)

```r
model <- transcribe("whisper-tiny")
audio <- system.file(package = "audio.transcribe", "samples", "jfk.wav")
## language: a language code or NULL / 'auto' to let the model detect it
trans <- predict(model, newdata = audio)
trans$language
```

```
[1] "en"
```

```r
## timestamps: 'auto', 'none', 'segment', 'word' or 'token'
trans <- predict(model, newdata = audio, language = "en", timestamps = "segment")
trans$segments
```

```
  segment from   to
1       1    0 10.5
                                                                                                        text
1 And so my fellow Americans ask not what your country can do for you, ask what you can do for your country.
  speaker
1      NA
```

```r
## context prompt or custom vocabulary
trans <- predict(model, newdata = audio, prompt = "A speech of John F. Kennedy")
trans <- predict(model, newdata = audio, vocabulary = c("BNOSAC", "transcribe.cpp"))
## numeric vector of 16 kHz audio samples in [-1, 1]
x     <- transcribe_read_wav(audio)
str(x)
```

```
List of 2
 $ samples    : num [1:176000] 0 0 0 0 0 0 0 0 0 0 ...
 $ sample_rate: int 16000
```

```r
trans <- predict(model, newdata = x$samples)
trans$text
```

```
[1] "And so my fellow Americans ask not what your country can do for you, ask what you can do for your country."
```

Whisper models can translate to English with `task = "translate"`. Use a larger model than `whisper-tiny` for this, e.g. `whisper-small` (`whisper-large-v3-turbo` does not support translation).

```r
model <- transcribe("whisper-small")
audio <- system.file(package = "audio.transcribe", "samples", "fleurs-nl.wav")
trans <- predict(model, newdata = audio, language = "nl", task = "translate")
trans
```

```
transcribe.cpp transcription of 14.6 seconds of audio (took 2.44 seconds)
The first Christmas blossom parties of Japan were organized by the
Kaiser and were meant only for himself and other illustrious creatures
of the Kaiser's court.
```

Other model specific options are `punctuation`, `itn` (inverse text normalisation), `diarize` (speaker attribution), `style` ('verbatim' or 'clean') and `target_language`.

### Audio which is not 16 kHz WAV

transcribe.cpp needs 16 kHz mono audio. Use for example R package [av](https://cran.r-project.org/package=av) to convert your audio.

```r
library(av)
av_audio_convert("audio.mp3", output = "audio.wav", format = "wav", channels = 1, sample_rate = 16000)
trans <- predict(model, newdata = "audio.wav")
```

### Long audio

Some model families handle long audio themselves (e.g. Whisper and Parakeet). Models with an LLM-style decoder (e.g. Qwen3-ASR, Voxtral, Granite, Canary, Cohere) have a maximum audio length, shown as `max_audio_seconds` in `model$info` and as `max_audio_s` in `transcribe_models()`. Split longer audio yourself, e.g. at pauses found with a voice activity detector like R package [audio.vadwebrtc](https://github.com/bnosac/audio.vadwebrtc).

## Support in text mining

Need support in text mining?
Contact BNOSAC: http://www.bnosac.be
