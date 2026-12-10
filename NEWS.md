## CHANGES IN audio.transcribe VERSION 0.1.2

- Fix the R CMD check warnings and notes, keeping the upstream transcribe.cpp and ggml sources as much as possible intact
  - src/tcpp/CMakeLists.txt: add option R_CRAN_COMPATIBILITY, set by configure
  - with R_CRAN_COMPATIBILITY, src/r-cran-compatibility/r-cran-compatibility.h is force-included in all C/C++ files of transcribe.cpp and ggml: output on stdout/stderr goes to the R console and abort() gives an R error
  - the R specific code is in src/r-cran-compatibility: r-cran-compatibility.cpp (stdout/stderr, std::cout/std::cerr, abort(), the log messages of transcribe.cpp and interrupting a transcription with CTRL+C)
  - src/tcpp/ggml/src/ggml.c and ggml.cpp: with R_CRAN_COMPATIBILITY, no backtrace (forking gdb/lldb) and no terminate handler
  - src/tcpp/src/transcribe-log.h: use the gnu_printf format attribute with MinGW such that %zu is not reported as an invalid format
  - src/tcpp/src/arch/gigaam/encoder.cpp and model.cpp: larger buffers for the enc.stage.%zu.out tensor names (-Wformat-truncation), submitted upstream
  - src/tcpp/src/CMakeLists.txt: ACCELERATE_NEW_LAPACK on macOS (the old CBLAS interface of Accelerate is deprecated)
  - src/tcpp/ggml/src/ggml-cpu: removed the pragmas which suppress compiler diagnostics, with R_CRAN_COMPATIBILITY GGML_ALL_WARNINGS is turned off
  - src/Makevars is written with LF line endings and the cmake build folder src/build is removed after linking
  - configure and cleanup are executable, C++17 is a separate entry in SystemRequirements
  - non-portable file paths of more than 100 bytes: src/transcribe-cpp is renamed to src/tcpp, src/tcpp/ggml/src/ggml-cuda/template-instances to ggml-cuda/ti and src/tcpp/ggml/src/ggml-vulkan/vulkan-shaders/feature-tests to vulkan-shaders/ft (adapted in ggml/cmake/common.cmake, ggml/src/ggml-cuda/CMakeLists.txt and ggml/src/ggml-vulkan/CMakeLists.txt). Redo these renames when copying a new version of transcribe.cpp

## CHANGES IN audio.transcribe VERSION 0.1.1

- All examples of the documentation are run (no dontrun or donttest): they download the models to tempdir(), use 1 thread and remove the models afterwards
- predict.transcribe examples on the Dutch sample inst/samples/fleurs-nl.wav with whisper-small, parakeet-tdt-0.6b-v3, cohere-transcribe-2.0-nano and qwen3-asr-0.6b
- Unit tests (only at home) with cohere-transcribe-2.0 and voxtral-mini-3b-2507 on the Dutch sample
- transcribe and predict.transcribe: argument verbose is now TRUE/FALSE and defaults to FALSE. With verbose = TRUE the informational messages, warnings and errors of transcribe.cpp are shown. Errors are always added to the R error message.

## CHANGES IN audio.transcribe VERSION 0.1.0

- Initial version based on transcribe.cpp version 0.6.0, commit fcdf11ce393741db1bf7a84c9d3b6d74c6684866 (Mon Dec 7 2026)
  - only the CPU, CUDA, Vulkan and Metal backends of ggml are included (src/tcpp/ggml/src), the other ggml backends, the examples, tests, tools, bindings, scripts and docs of transcribe.cpp are removed
  - src/tcpp/CMakeLists.txt: record the upstream commit as there is no .git folder and add the transcribe-linkprobe target which is used by configure to find out what to link to
  - src/tcpp/ggml/src/ggml-cpu/ggml-cpu.c: do not use THREAD_POWER_THROTTLING_STATE with MinGW as the headers of Rtools do not define it
  - src/wav: WAV reader from the examples/common folder of transcribe.cpp
- transcribe.cpp and ggml are built with cmake in the configure script
  - CPU backend by default, Metal on Apple Silicon
  - set environment variable TRANSCRIBE_CUDA=1 or TRANSCRIBE_VULKAN=1 before installation to enable the CUDA or Vulkan backend
- Added function transcribe to load a model, predict.transcribe to transcribe audio
- Added transcribe_models to list the pretrained models and transcribe_download_model to download them from https://huggingface.co/handy-computer
- Added transcribe_devices, transcribe_version and transcribe_read_wav
