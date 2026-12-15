#!/usr/bin/env bash
# mayhem/build.sh — builds the audio.cpp fuzz harnesses (libFuzzer + standalone reproducers) and
# upstream's own ctest unit-test suite (upstream CMake, separate tree) for mayhem/test.sh.
#
# The fuzzed parsers are compiled straight from upstream's sources (the engine_core files they
# need) plus the vendored cJSON / libyaml / utf8proc / llama_tokenizer, with the defines upstream's
# CMakeLists.txt uses, instead of configuring the 4000-line CMake project with every model. The
# weight-container readers (torch .pth, GGUF, safetensors tensor source, adapters) also need ggml,
# which is built sanitized + SanCov from the vendored external/ggml with its own CMake (CPU only).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export CC CXX
cd "$SRC"

INCLUDES=(-I"$SRC/include" -I"$SRC/external/cJSON" -I"$SRC/external/libyaml/include"
          -I"$SRC/external/utf8proc" -I"$SRC/external/ggml/include" -I"$SRC/external/llama_tokenizer" -I"$SRC/app/server"
          -I"$SRC/app/common" -I"$SRC/mayhem/harnesses" -I"$SRC/tests/unittests" -I"$SRC/build-mayhem-generated")
DEFINES=(-DYAML_DECLARE_STATIC=1 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -DYAML_VERSION_MAJOR=0
         -DYAML_VERSION_MINOR=2 -DYAML_VERSION_PATCH=5 '-DYAML_VERSION_STRING="0.2.5"' -DUTF8PROC_STATIC)

LIB_CXX=(src/framework/audio/wav_reader.cpp src/framework/midi/midi_file.cpp
         src/framework/io/{json,yaml,safetensors,config,filesystem,text}.cpp
         src/framework/tokenizers/{hf_tokenizer_json,hf_unigram}.cpp
         app/server/multipart.cpp app/common/base64.cpp
         src/framework/assets/{torch_bin,tensor_source,gguf_metadata,weight_adapter,weight_adapter_source,weight_norm_folding}.cpp
         src/framework/core/{backend,module,execution_context,host_memory}.cpp
         src/framework/debug/{trace,profiler}.cpp src/framework/io/binary.cpp src/framework/model_spec/{schema,options,metadata}.cpp src/framework/runtime/task_vocabulary.cpp
         src/framework/tokenizers/llama_bpe.cpp external/llama_tokenizer/{bpe-core,unicode,unicode-data}.cpp
         app/server/server_protocol.cpp app/cli/{request,args}.cpp src/framework/model_spec/package.cpp
         src/framework/runtime/{session,options}.cpp src/framework/assets/resource_bundle.cpp
         src/framework/audio/{output_processing,wav_writer}.cpp)
for f in src/framework/text/*.cpp src/framework/text/TN/*.cpp src/framework/text/transliteration/*.cpp; do
    case "$f" in
        */espeak_*) ;;   # espeak needs libespeak-ng
        *) LIB_CXX+=("$f") ;;
    esac
done
LIB_C=(external/cJSON/cJSON.c external/libyaml/src/{api,reader,scanner,parser,loader}.c
       external/utf8proc/utf8proc.c)

# compile_lib <outdir> <cflags...>: objects for every LIB_* source into <outdir>, then <outdir>/libaudiocpp_fuzz.a
compile_lib() {
    local out="$1"; shift
    mkdir -p "$out"
    export OUT_DIR="$out" EXTRA_FLAGS="$*" INC="${INCLUDES[*]}"
    printf '%s\n' "${LIB_CXX[@]}" | xargs -P "$MAYHEM_JOBS" -I{} sh -c \
        'o="$OUT_DIR/$(echo "{}" | tr / _).o"; $CXX -std=c++17 $EXTRA_FLAGS $INC "$@" -c "{}" -o "$o"' _ "${DEFINES[@]}"
    printf '%s\n' "${LIB_C[@]}" | xargs -P "$MAYHEM_JOBS" -I{} sh -c \
        'o="$OUT_DIR/$(echo "{}" | tr / _).o"; $CC $EXTRA_FLAGS $INC "$@" -c "{}" -o "$o"' _ "${DEFINES[@]}"
    rm -f "$out/libaudiocpp_fuzz.a"
    ar rcs "$out/libaudiocpp_fuzz.a" "$out"/*.o
}

# Generated headers, made the way upstream's CMakeLists.txt makes them: model_specs.inc holds the
# built-in model specs only for an AUDIOCPP_DEPLOYMENT_BUILD (empty otherwise, as here), and
# audiocpp_openapi.h embeds app/server/server_contract.json as a byte array.
GEN="$SRC/build-mayhem-generated"
mkdir -p "$GEN"
: > "$GEN/model_specs.inc"
{ printf '#pragma once\nnamespace minitts::server {\ninline constexpr unsigned char kAudioCppOpenApiJson[] = {'
  od -An -v -tx1 "$SRC/app/server/server_contract.json" | tr -s ' \n' ' ' | sed 's/ \([0-9a-f][0-9a-f]\)/0x\1,/g'
  printf '};\n}\n'; } > "$GEN/audiocpp_openapi.h"

# -fsanitize=fuzzer-no-link: SanCov edge instrumentation on the project code, so libFuzzer/Mayhem
# get coverage feedback from the parsers and not only from the harness.
COV_FLAGS="-fsanitize=fuzzer-no-link"

# 0) ggml, vendored. Its GGUF reader (external/ggml/src/gguf.cpp) is what fuzz_gguf parses and the
# tensor/adapter readers go through, so it is a target, not an incidental dependency: built
# sanitized + SanCov + DWARF 3, as a Debug build (no -DNDEBUG; the *_FLAGS_DEBUG override keeps
# CMake's plain -g from overriding -gdwarf-3). Re-running reuses the configured tree.
GGML_OUT="$SRC/build-mayhem-ggml"
GGML_FLAGS="-O1 $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS"
cmake -S "$SRC/external/ggml" -B "$GGML_OUT" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_SHARED_LIBS=OFF \
    -DGGML_NATIVE=OFF -DGGML_OPENMP=OFF -DGGML_BUILD_TESTS=OFF -DGGML_BUILD_EXAMPLES=OFF \
    -DCMAKE_C_FLAGS="$GGML_FLAGS" -DCMAKE_CXX_FLAGS="$GGML_FLAGS" \
    -DCMAKE_C_FLAGS_DEBUG="$DEBUG_FLAGS" -DCMAKE_CXX_FLAGS_DEBUG="$DEBUG_FLAGS"
cmake --build "$GGML_OUT" -j"$MAYHEM_JOBS"
GGML_LIBS=("$GGML_OUT/src/libggml.a" "$GGML_OUT/src/libggml-cpu.a" "$GGML_OUT/src/libggml-base.a")

# 1) The project's parsers, sanitized + DWARF 3.
FUZZ_OUT="$SRC/build-mayhem-fuzz"
compile_lib "$FUZZ_OUT" -O1 $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$FUZZ_OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FUZZ_OUT/standalone_main.o"
TARGETS=(fuzz_wav_reader fuzz_midi_file fuzz_safetensors_index fuzz_hf_tokenizer_json fuzz_hf_unigram
         fuzz_multipart fuzz_json_yaml fuzz_text_normalize fuzz_torch_bin fuzz_gguf fuzz_safetensors_source
         fuzz_weight_adapter fuzz_llama_bpe fuzz_model_spec fuzz_text_prepare fuzz_http_request fuzz_request_json)
for t in "${TARGETS[@]}"; do
    $CXX -std=c++17 -O1 $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS "${INCLUDES[@]}" "${DEFINES[@]}" \
        -c "$SRC/mayhem/harnesses/$t.cpp" -o "$FUZZ_OUT/$t.o"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FUZZ_OUT/$t.o" "$FUZZ_OUT/lsan_off.o" \
        "$FUZZ_OUT/libaudiocpp_fuzz.a" "${GGML_LIBS[@]}" -lpthread -lm -o "$SRC/$t"
    $CXX $SANITIZER_FLAGS $COV_FLAGS $DEBUG_FLAGS "$FUZZ_OUT/standalone_main.o" "$FUZZ_OUT/$t.o" "$FUZZ_OUT/lsan_off.o" \
        "$FUZZ_OUT/libaudiocpp_fuzz.a" "${GGML_LIBS[@]}" -lpthread -lm -o "$SRC/$t-standalone"
done

# 3) Upstream's own unit-test suite, configured the way upstream CI does it
# (.github/workflows/linux-build.yml: Debug, ENGINE_BUILD_TESTS=ON, CUDA/Vulkan off) in a separate
# tree with the normal flags (no sanitizers), for mayhem/test.sh to run with ctest. CPU only, no
# OpenMP and no -march=native (the image is built on one host and run on others).
# AUDIOCPP_MODEL_SET selects the linked models; the tests in cmake/tests/unit.cmake that need a model
# are registered only when that model is linked.
: "${AUDIOCPP_TEST_MODEL_SET:=core}"
CTEST_OUT="$SRC/build-mayhem-ctest"
cmake -S "$SRC" -B "$CTEST_OUT" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DAUDIOCPP_VERSION=ci \
    -DENGINE_ENABLE_CUDA=OFF -DENGINE_ENABLE_VULKAN=OFF -DENGINE_ENABLE_OPENMP=OFF \
    -DENGINE_ENABLE_NATIVE_CPU=OFF -DENGINE_BUILD_TESTS=ON -DAUDIOCPP_MODEL_SET="$AUDIOCPP_TEST_MODEL_SET" \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_C_FLAGS_DEBUG="$DEBUG_FLAGS" -DCMAKE_CXX_FLAGS_DEBUG="$DEBUG_FLAGS"
cmake --build "$CTEST_OUT" -j"$MAYHEM_JOBS"
