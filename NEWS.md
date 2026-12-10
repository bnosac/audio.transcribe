## CHANGES IN audio.transcribe VERSION 0.1.1

- transcribe and predict.transcribe: argument verbose is now TRUE/FALSE and defaults to FALSE. With verbose = TRUE the informational messages, warnings and errors of transcribe.cpp are shown. Errors are always added to the R error message.

## CHANGES IN audio.transcribe VERSION 0.1.0

- Initial version based on transcribe.cpp version 0.6.0, commit fcdf11ce393741db1bf7a84c9d3b6d74c6684866 (Mon Dec 7 2026)
  - only the CPU, CUDA, Vulkan and Metal backends of ggml are included (src/transcribe-cpp/ggml/src), the other ggml backends, the examples, tests, tools, bindings, scripts and docs of transcribe.cpp are removed
  - src/transcribe-cpp/CMakeLists.txt: record the upstream commit as there is no .git folder and add the transcribe-linkprobe target which is used by configure to find out what to link to
  - src/transcribe-cpp/ggml/src/ggml-cpu/ggml-cpu.c: do not use THREAD_POWER_THROTTLING_STATE with MinGW as the headers of Rtools do not define it
  - src/wav: WAV reader from the examples/common folder of transcribe.cpp
- transcribe.cpp and ggml are built with cmake in the configure script
  - CPU backend by default, Metal on Apple Silicon
  - set environment variable TRANSCRIBE_CUDA=1 or TRANSCRIBE_VULKAN=1 before installation to enable the CUDA or Vulkan backend
- Added function transcribe to load a model, predict.transcribe to transcribe audio
- Added transcribe_models to list the pretrained models and transcribe_download_model to download them from https://huggingface.co/handy-computer
- Added transcribe_devices, transcribe_version and transcribe_read_wav
