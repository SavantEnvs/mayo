#!/usr/bin/env bash
# mayhem/build.sh — builds Mayo's MayoCore + MayoIO static libraries with the sanitizer/debug flags,
# links one libFuzzer binary + one -standalone reproducer per harness in mayhem/harnesses/, and
# builds upstream's own QtTest suites (test-base, test-io, test-graphics, test-measure, test-app) with normal flags for mayhem/test.sh.
# OpenCascade (7.8, libocct-*-dev) and Qt 6 (qt6-base-dev) come from apt (Dockerfile), so the
# re-run is air-gapped. Build dirs are build-* (gitignored upstream). Idempotent: re-running
# reuses both CMake build dirs.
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

COMMON_CMAKE=(-G Ninja -DMayo_BuildApp=OFF -DMayo_BuildConvCli=OFF -DMayo_BuildPluginAssimp=OFF)

# 1) Sanitized + DWARF-3 build of the fuzzed libraries (MayoCore, MayoIO incl. bundled miniply/fmt).
#    -fsanitize=fuzzer-no-link adds SanCov edge instrumentation to the project code.
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
cmake -S . -B build-fuzz "${COMMON_CMAKE[@]}" -DMayo_BuildTests=OFF -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_C_FLAGS="$FUZZ_CFLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_CFLAGS" -DCMAKE_CXX_FLAGS_DEBUG="-O1"
cmake --build build-fuzz -j"$MAYHEM_JOBS" --target MayoIO MayoCore

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
OCC_LIBS=()
for l in /usr/lib/x86_64-linux-gnu/libTK*.so; do
    n=$(basename "$l" .so); OCC_LIBS+=("-l${n#lib}")
done
INC=(-I"$SRC/src" -I"$SRC/src/3rdparty" -I"$SRC/build-fuzz" -I/usr/include/opencascade)
LINK=("$SRC/build-fuzz/libMayoIO.a" "$SRC/build-fuzz/libMayoCore.a" -Wl,--as-needed "${OCC_LIBS[@]}" -Wl,--no-as-needed -lpthread)
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o build-fuzz/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o build-fuzz/standalone_main.o
# fuzz_settings_ini also compiles the Qt-Core-only app/settings sources mayo-conv uses
# (AppModule, recent files, QSettingsStorage) with the same flags.
QT_INC=(-I/usr/include/x86_64-linux-gnu/qt6 -I/usr/include/x86_64-linux-gnu/qt6/QtCore -fPIC)
APP_SRCS=(src/app/app_module.cpp src/app/app_module_properties.cpp src/app/app_ui_state.cpp
          src/app/brep_meshing.cpp src/app/recent_files.cpp src/app/qstring_utils.cpp
          src/qtbackend/qsettings_storage.cpp src/qtcommon/qstring_conv.cpp src/qtcommon/qtcore_utils.cpp)
mkdir -p build-fuzz/app
APP_OBJS=()
for s in "${APP_SRCS[@]}"; do
    o="build-fuzz/app/$(basename "$s" .cpp).o"
    $CXX -std=c++17 $FUZZ_CFLAGS -O1 -DQT_DISABLE_DEPRECATED_BEFORE=0x050F00 -DQT_IMPLICIT_QFILEINFO_CONSTRUCTION \
        "${INC[@]}" "${QT_INC[@]}" -c "$s" -o "$o"
    APP_OBJS+=("$o")
done
for h in fuzz_dxf_import fuzz_ply_import fuzz_off_import fuzz_any_import_export fuzz_mesh_import_export \
         fuzz_property_conversion fuzz_settings_ini; do
    extra=()
    [ "$h" = fuzz_settings_ini ] && extra=("${APP_OBJS[@]}" -lQt6Core)
    $CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 "${INC[@]}" "${QT_INC[@]}" -c "$SRC/mayhem/harnesses/$h.cpp" -o "build-fuzz/$h.o"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "build-fuzz/$h.o" build-fuzz/lsan_off.o "${extra[@]}" "${LINK[@]}" -o "$SRC/$h"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "build-fuzz/$h.o" build-fuzz/standalone_main.o build-fuzz/lsan_off.o "${extra[@]}" "${LINK[@]}" -o "$SRC/$h-standalone"
done

# 3) Upstream test suites (QtTest) with the project's normal flags, for mayhem/test.sh.
cmake -S . -B build-tests "${COMMON_CMAKE[@]}" -DMayo_BuildTests=ON -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build build-tests -j"$MAYHEM_JOBS" --target test-base test-io test-graphics test-measure test-app
