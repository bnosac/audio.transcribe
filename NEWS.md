## CHANGES IN audio.transcribe VERSION 0.1.1

- All examples of the documentation are run (no dontrun or donttest): they download the models to tempdir(), use 1 thread and remove the models afterwards
- predict.transcribe examples on the Dutch sample inst/samples/fleurs-nl.wav with whisper-small, parakeet-tdt-0.6b-v3, cohere-transcribe-2.0-nano and qwen3-asr-0.6b
- Unit tests (only at home) with cohere-transcribe-2.0 and voxtral-mini-3b-2507 on the Dutch sample
- transcribe and predict.transcribe: argument verbose is now TRUE/FALSE and defaults to FALSE. With verbose = TRUE the informational messages, warnings and errors of transcribe.cpp are shown. Errors are always added to the R error message.

## CHANGES IN audio.transcribe VERSION 0.1.0

- Initial version based on transcribe.cpp version 0.6.0, commit fcdf11ce393741db1bf7a84c9d3b6d74c6684866 (Mon Dec 7 2026)
  - transcribe.cpp is in src/transcribe
  - only the CPU, CUDA, Vulkan and Metal backends of ggml are included (src/transcribe/ggml/src), the other ggml backends, the examples, tests, tools, bindings, scripts and docs of transcribe.cpp are removed
  - folders renamed such that all file paths are at most 100 bytes (as required by R CMD check): src/transcribe/ggml/src/ggml-cuda/template-instances to ti, src/transcribe/ggml/src/ggml-vulkan/vulkan-shaders/feature-tests to ft
  - src/transcribe/CMakeLists.txt: record the upstream commit as there is no .git folder, add the transcribe-linkprobe target which is used by configure to find out what to link to and add option TRANSCRIBE_R_PACKAGE
  - with TRANSCRIBE_R_PACKAGE, src/r-compat/transcribe-r-compat.h is force-included in all C/C++ files of transcribe.cpp and ggml: output on stdout/stderr goes to the R console and abort() gives an R error
  - src/transcribe/ggml/src/ggml.c and ggml.cpp: with TRANSCRIBE_R_PACKAGE, no backtrace (forking gdb/lldb) and no terminate handler
  - src/transcribe/src/transcribe-log.h: use the gnu_printf format attribute with MinGW such that %zu is not reported as an invalid format
  - src/transcribe/src/arch/gigaam: larger buffers for tensor names (-Wformat-truncation)
  - src/transcribe/src/CMakeLists.txt: ACCELERATE_NEW_LAPACK on macOS (the old CBLAS interface of Accelerate is deprecated)
  - src/transcribe/ggml/src/ggml-cpu: removed the pragmas which suppress compiler diagnostics
  - src/transcribe/ggml/src/ggml-cpu/ggml-cpu.c: do not use THREAD_POWER_THROTTLING_STATE with MinGW as the headers of Rtools do not define it
  - src/wav: WAV reader from the examples/common folder of transcribe.cpp
- transcribe.cpp and ggml are built with cmake in the configure script
  - CPU backend by default, Metal on Apple Silicon
  - set environment variable TRANSCRIBE_CUDA=1 or TRANSCRIBE_VULKAN=1 before installation to enable the CUDA or Vulkan backend
- Added function transcribe to load a model, predict.transcribe to transcribe audio
- Added transcribe_models to list the pretrained models and transcribe_download_model to download them from https://huggingface.co/handy-computer
- Added transcribe_devices, transcribe_version and transcribe_read_wav
