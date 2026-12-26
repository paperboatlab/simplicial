#!/bin/sh
# usage: sh make_pch.sh <sdk> : precompiles paperboat/sdk.hpp as a station module's build reads it, into <sdk>/pch/,
# where that build takes it from (with_pch.sh). For an installed WebAssembly SDK, once, on the machine that builds the
# modules: paperboat's build image runs it. With WASI_SDK_PREFIX's compiler.
set -eu
: "${WASI_SDK_PREFIX:?the wasi-sdk the SDK was built with}"
sdk=$(cd "$1" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
rm -rf "$sdk/pch"
mkdir "$sdk/pch" "$work/station"
printf '#include <paperboat/sdk.hpp>\n' >"$work/station/main.cpp"
printf '#include <paperboat/sdk.hpp>\n' >"$sdk/pch/sdk.hpp"
cmake -S "$here" -B "$work/build" -G Ninja -DSTATION_DIR="$work/station" -DPAPERBOAT_SDK="$sdk" \
  -DCMAKE_TOOLCHAIN_FILE="$WASI_SDK_PREFIX/share/cmake/wasi-sdk-p1.cmake" -DWASI_SDK_PREFIX="$WASI_SDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_LAUNCHER= >/dev/null  # the compiler's own command, no wrapper's
# main.cpp's own command, so the header is read with a station's flags
compile=$(ninja -C "$work/build" -t commands station_module | grep -F -- "-c $work/station/main.cpp")
flags=${compile%% -MD *}
# its templates instantiated in it: half of what the header saves
eval "$flags -fpch-instantiate-templates -x c++-header \"$sdk/pch/sdk.hpp\" -o \"$sdk/pch/sdk.hpp.pch\""
# a header that doesn't load would only be passed over, and every build would be slow without a word
eval "$flags -Xclang -include-pch -Xclang \"$sdk/pch/sdk.hpp.pch\" -fsyntax-only \"$work/station/main.cpp\""
