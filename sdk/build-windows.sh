#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Canadian-cross build: bootstrap the target runtime, then the PE compiler.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source "$here/common.sh"
python3 -I "$here/windows_inputs.py" "$work"

win="$work/windows"
cross="$win/tools/cross/usr"
ucrt="$win/tools/native/ucrt64"
target=x86_64-w64-mingw32
export PATH="$cross/bin:$PATH"
cross_cc="$target-gcc"
cross_cxx="$target-g++"
runtime="$win/runtime"
cross_obj="$win/cross-build"
host_obj="$win/native-build"
stage="$win/stage"
libs="$win/host-libs"
prefix="$win/prefix"
rel="gcc/$target/17.0.0"
mkdir -p "$libs/include" "$libs/lib" "$cross_obj" "$host_obj" "$runtime/$target" "$stage"
record_host "$cross_obj" "${CC:-gcc}" "${CXX:-g++}" "$cross_cc" "$cross_cxx"
record_host "$host_obj" "$cross_cc" "$cross_cxx"
# GCC expects a complete C runtime and binutils in the target prefix.
if [[ ! -f "$runtime/.seed" ]]; then
  rsync -a "$cross/$target/" "$runtime/$target/"
  touch "$runtime/.seed"
fi
args=("${base_args[@]}" --target="$target" --enable-static --enable-libstdcxx-time=yes
  --enable-libstdcxx-filesystem-ts=yes --enable-lto --enable-libgomp
  --disable-sjlj-exceptions --with-dwarf2 --enable-tls)
cd "$cross_obj"
if [[ ! -f Makefile ]]; then
  CFLAGS="$opts" CXXFLAGS="$opts" "$src/configure" --prefix="$runtime" \
    --with-system-zlib "${args[@]}"
fi
targets=(gcc target-libgcc target-libstdc++-v3 target-libatomic target-libgomp)
make -j"$jobs" "${make_args[@]}" "${targets[@]/#/all-}"
# A configure test can mistake an unavailable frontend for a missing libc
# feature and still produce working binaries with incomplete C++ headers.
for log in "$cross_obj/$target"/libstdc++-v3/config.log; do
  if [[ -f "$log" ]] && grep -Eq "(cannot execute|cannot exec).*'(cc1plus|cc1)'|Text file busy" "$log"; then
    echo "Compiler unavailable during runtime configuration. Reconfigure the runtime in a clean tree. See $log" >&2
    exit 1
  fi
done
make -j"$jobs" "${make_args[@]}" "${targets[@]/#/install-}"
# A cross build can inhibit the gcov entry points despite an available CRT.
make -C "$cross_obj/$target/libgcc" -j"$jobs" INHIBIT_LIBC_CFLAGS= \
  -W "$src/libgcc/libgcov.h" libgcov.a
"$target-nm" -g --defined-only "$cross_obj/$target/libgcc/libgcov.a" | grep -w __gcov_exit
cp "$cross_obj/$target/libgcc/libgcov.a" "$runtime/lib/$rel/"
for lib in gmp mpfr mpc; do
  cp "$ucrt/include/$lib.h" "$libs/include/"
  cp "$ucrt/lib/lib$lib.dll.a" "$libs/lib/lib$lib.a"
done
cp "$ucrt/include"/{zconf.h,zlib.h} "$libs/include/"
cp "$ucrt/lib/libz.a" "$libs/lib/"

cd "$host_obj"
if [[ ! -f Makefile ]]; then
  CC="$cross_cc" CXX="$cross_cxx" CFLAGS="$opts" CXXFLAGS="$opts" \
    LDFLAGS="-static -static-libgcc -static-libstdc++" "$src/configure" \
    --build=x86_64-pc-linux-gnu --host="$target" --prefix=/ucrt64 \
    --disable-win32-registry --with-gmp="$libs" --with-mpfr="$libs" --with-mpc="$libs" \
    --disable-plugin --disable-libstdcxx-debug --without-zstd "${args[@]}"
fi
make -j"$jobs" all-gcc
make -j"$jobs" DESTDIR="$stage" install-gcc
native="$stage/ucrt64"
mkdir -p "$prefix/bin" "$prefix/lib/$rel" "$prefix/libexec/$rel" "$prefix/include"
rsync -aL --exclude=/c++/16.2.0 "$runtime/$target/include/" "$prefix/include/"
rsync -aL --exclude='*.la' --exclude='*.dll' --exclude='*.py' \
  --exclude='libquadmath*' --exclude='libgfortran*' --exclude='libobjc*' \
  "$runtime/$target/lib/" "$prefix/lib/"
for lib in "$runtime/lib/$rel" "$native/lib/$rel"; do
  rsync -aL --exclude='plugin' --exclude='testsuite' --exclude='install-tools' \
    "$lib/" "$prefix/lib/$rel/"
done
cp "$runtime/$target"/lib/*.dll "$prefix/bin/"
for f in libmpfr-6.dll libgmp-10.dll libmpc-3.dll libintl-8.dll libz-1.dll libzstd.dll \
         libiconv-2.dll libwinpthread-1.dll ld.exe as.exe ar.exe ranlib.exe objcopy.exe \
         objdump.exe nm.exe dlltool.exe windres.exe strip.exe; do
  cp "$ucrt/bin/$f" "$prefix/bin/"
done
for f in cc1 cc1plus collect2 lto-wrapper lto1; do
  "$target-strip" "$native/libexec/$rel/$f.exe" -o "$prefix/libexec/$rel/$f.exe"
done
for f in g++ gcc cpp gcov gcov-tool gcov-dump; do
  "$target-strip" "$native/bin/$f.exe" -o "$prefix/bin/$f.exe"
done
cp "$prefix/bin"/{libgmp-10.dll,libmpc-3.dll,libmpfr-6.dll} "$prefix/libexec/$rel/"
python3 -I "$here/prepare.py" --src "$src" --install "$prefix"
cp "$here/windows-sources.json" "$prefix/share/cxc/"
for d in "$ucrt/share/licenses" "$cross/share/licenses"; do
  if [[ -d "$d" ]]; then rsync -aL "$d/" "$prefix/share/cxc/licenses/"; fi
done
cd "$root/dev"
mkdir -p "$win/engine"
"$target-windres" --use-temp-file cxc.rc "$win/engine/manifest.o"
python3 -I "$here/driver_inputs.py" --build "$host_obj" --prefix "$prefix" \
  --objcopy "$target-objcopy" --target windows --resource "$win/engine/manifest.o"
make -j"$jobs" CPPGM_TEST_RUNNER=0 CPPGM_HOST_CXX=g++ CXX="$cross_cxx" \
  OBJ="$win/engine" CC_FLAGS="$engine_opts -static -Wl,--stack,16777216,--no-insert-timestamp -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_FILE_OFFSET_BITS=64" \
  CXC_GNU_BUILD="$host_obj" CXC_RESOURCE="$win/engine/manifest.o" \
  CXC_LINK_FLAGS=-municode CXC_OBJCOPY="$target-objcopy" CXC_GNU_EXTRA_LIBS=-lws2_32 \
  CXC_OUTPUT="$prefix/bin/cxc-native.exe" CXC_HOSTED_OUTPUT="$prefix/bin/cxc.exe" cxc cxc-sdk
"$target-strip" "$prefix/bin/cxc.exe" "$prefix/bin/cxc-native.exe"
build_runtime "$prefix" "$runtime/bin/$target-g++" "$target" "$target-ar"
python3 -I "$here/cpp2_component.py" build --prefix "$prefix" --compiler "$runtime/bin/$target-g++" --host windows
python3 -I "$here/describe_sdk.py" "$prefix"
printf 'Windows SDK in %s\n' "$prefix"
