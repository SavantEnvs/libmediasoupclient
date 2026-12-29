#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# The full library needs a prebuilt libwebrtc (not buildable here), so — as the upstream tests are not
# either — we compile only the libwebrtc-free layers the fuzz targets exercise: src/ortc.cpp,
# src/scalabilityMode.cpp, src/Logger.cpp, src/sdp/*.cpp and libsdptransform (+ its bundled json.hpp).
# The three libwebrtc headers they include are replaced by mayhem/stubs (see the PR description).
DEP=/opt/toolchains/deps/libsdptransform-1.2.10/src
[ -f "$DEP/include/sdptransform.hpp" ] || { echo "missing $DEP (Dockerfile fetches it)" >&2; exit 1; }

# Out-of-tree, in /mayhem/build (covered by upstream's .gitignore `/build/`).
B="$SRC/build"
mkdir -p "$B/fuzz" "$B/test"

INC="-I$SRC/include -I$SRC/mayhem -I$SRC/mayhem/stubs -I$DEP/include"
LIB_SRCS="src/ortc.cpp src/scalabilityMode.cpp src/Logger.cpp src/sdp/MediaSection.cpp src/sdp/RemoteSdp.cpp src/sdp/Utils.cpp"
DEP_SRCS="$DEP/src/grammar.cpp $DEP/src/parser.cpp $DEP/src/writer.cpp"

# 1) Sanitized + SanCov-instrumented project objects (fuzz-no-link even when SANITIZER_FLAGS is empty).
FUZZ_CXXFLAGS="-std=c++20 -O1 $SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS $INC"
compile() { # <flags> <outdir> <src>
  local o="$2/$(echo "$3" | tr '/' '_').o"
  $CXX $1 -c "$3" -o "$o"
}
export -f compile; export CXX
printf '%s\n' $LIB_SRCS $DEP_SRCS | xargs -P "$MAYHEM_JOBS" -I{} bash -c 'compile "$0" "$1" "$2"' "$FUZZ_CXXFLAGS" "$B/fuzz" {}
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/fuzz/standalone_main.o"
rm -f "$B/fuzz/libmsc.a"
llvm-ar rcs "$B/fuzz/libmsc.a" "$B"/fuzz/src_*.o "$B"/fuzz/*_grammar.cpp.o "$B"/fuzz/*_parser.cpp.o "$B"/fuzz/*_writer.cpp.o

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
for t in fuzz_sdp_utils fuzz_ortc_caps fuzz_ortc_validate fuzz_remote_sdp fuzz_scalability_mode; do
  $CXX $FUZZ_CXXFLAGS $LIB_FUZZING_ENGINE "mayhem/$t/harness.cpp" "$B/fuzz/libmsc.a" "$B/fuzz/lsan_off.o" -o "$SRC/$t"
  $CXX $FUZZ_CXXFLAGS "mayhem/$t/harness.cpp" "$B/fuzz/standalone_main.o" "$B/fuzz/libmsc.a" "$B/fuzz/lsan_off.o" -o "$SRC/$t-standalone"
done

# 3) Functional oracle: the same library sources with NORMAL flags (no sanitizers, no SanCov).
TEST_CXXFLAGS="-std=c++20 -O1 $COVERAGE_FLAGS $INC"
printf '%s\n' $LIB_SRCS $DEP_SRCS | xargs -P "$MAYHEM_JOBS" -I{} bash -c 'compile "$0" "$1" "$2"' "$TEST_CXXFLAGS" "$B/test" {}
$CXX $TEST_CXXFLAGS mayhem/oracle_test.cpp "$B"/test/*.o -o "$SRC/msc_oracle_test"
