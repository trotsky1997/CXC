#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Build the relocatable Linux hosted SDK from source, without a system install.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source "$here/common.sh"
linux_root="$work/linux"
obj="$linux_root/build"
dest="$linux_root/stage"
prefix="$dest/opt/cxc"
mkdir -p "$obj" "$dest"
cd "$obj"
build_cc=${CC:-gcc}
build_cxx=${CXX:-g++}
record_host "$obj" "$build_cc" "$build_cxx"
if [[ ! -f Makefile ]]; then
  CC="$build_cc" CXX="$build_cxx" \
  CFLAGS="$opts" CXXFLAGS="$opts" \
  "$src/configure" --prefix=/opt/cxc "${base_args[@]}" --with-system-zlib \
    --enable-default-pie --enable-default-ssp --enable-linker-build-id
fi
make -j"$jobs" "${make_args[@]}" all
# A configure test can mistake an unavailable frontend for a missing libc
# feature and still produce working binaries with incomplete C++ headers.
for log in "$obj"/*/libstdc++-v3/config.log; do
  if [[ -f "$log" ]] && grep -Eq "(cannot execute|cannot exec).*'(cc1plus|cc1)'|Text file busy" "$log"; then
    echo "Compiler unavailable during runtime configuration. Reconfigure the runtime in a clean tree. See $log" >&2
    exit 1
  fi
done
make -j"$jobs" "${make_args[@]}" DESTDIR="$dest" install-strip
python3 -I "$here/prepare.py" --src "$src" --install "$prefix"
python3 -I "$here/driver_inputs.py" --build "$obj" --prefix "$prefix" --host-config g++
if [[ -n "${CXC_BUILD_CX:-}" ]]; then
  python3 -I "$here/bootstrap.py" --cx "$CXC_BUILD_CX" --sdk "$work/producer" \
    --out "$linux_root/engine" --fresh-gnu "$prefix" -j "$jobs"
else
  # Stage zero only, when no runnable CX and CXC pair exists.
  make -j"$jobs" -C "$root/dev" CPPGM_HOST_CXX=g++ CXX="$build_cxx" \
    CPPGM_TEST_RUNNER=0 OBJ="$linux_root/engine" \
    CC_FLAGS="$engine_opts" CXC_GNU_BUILD="$obj" \
    CXC_OUTPUT="$prefix/bin/cxc-native" CXC_HOSTED_OUTPUT="$prefix/bin/cxc" cxc cxc-sdk
  strip "$prefix/bin/cxc" "$prefix/bin/cxc-native"
  build_runtime "$prefix" "$prefix/bin/cxc" x86_64-pc-linux-gnu ar
  python3 -I "$here/cpp2_component.py" build --prefix "$prefix" --compiler "$prefix/bin/cxc" --host linux
fi
"$prefix/bin/cxc" --version --json
python3 -I "$here/describe_sdk.py" "$prefix"
printf 'Linux SDK in %s\n' "$prefix"
