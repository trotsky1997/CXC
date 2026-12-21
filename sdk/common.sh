# SPDX-License-Identifier: Apache-2.0
# Usage: bash sdk/build-{linux,windows}.sh WORK [GCC_ARCHIVE]
: "${here:?missing script directory}"
root=$(dirname "$here")
export LC_ALL=C TZ=UTC SOURCE_DATE_EPOCH=1797120000
export PYTHONDONTWRITEBYTECODE=1
umask 022
unset CDPATH GCC_EXEC_PREFIX COMPILER_PATH CPATH CPLUS_INCLUDE_PATH C_INCLUDE_PATH LIBRARY_PATH
if (( $# < 1 || $# > 2 )); then
  echo "usage: bash $0 WORK [GCC_ARCHIVE]" >&2
  exit 2
fi
mkdir -p "$1"
work=$(realpath "$1")
if [[ "$work" == "/" || "$work" == "$root" || "$work$root" =~ [[:space:]] ]]; then
  echo 'Use a separate work directory and paths without spaces to build GCC.' >&2
  exit 2
fi
jobs=${JOBS:-$(nproc)}
if [[ -z "${JOBS:-}" && "$jobs" -gt 8 ]]; then jobs=8; fi
if ! [[ $jobs =~ ^[1-9][0-9]*$ ]]; then echo 'JOBS must be positive' >&2; exit 2; fi
archive=${2:-"$work/distfiles/gcc-17-20261213.tar.xz"}
src="$work/gcc"
python3 -I "$here/prepare.py" --src "$src" --archive "$archive"
base_args=(--enable-languages=c,c++ --disable-bootstrap --disable-multilib --enable-checking=release
  --disable-libstdcxx-pch --enable-threads=posix --enable-shared --disable-nls --disable-werror
  --disable-libcc1 --disable-libquadmath --disable-libssp --without-isl --with-arch=x86-64
  --with-tune=generic "--with-pkgversion=CXC hosted SDK 17-20261213")
opts="-O2 -g0 -ffile-prefix-map=$work=/usr/src/cxc -fdebug-prefix-map=$work=/usr/src/cxc"
target_opts="-O2 -g0 -ffile-prefix-map=$work=/usr/src/cxc"
make_args=("CFLAGS_FOR_TARGET=$target_opts" "CXXFLAGS_FOR_TARGET=$target_opts")
engine_opts="-std=gnu++11 -O2 -g0 -fno-strict-aliasing -DCPPGM_TELEMETRY_ENABLED=0 -ffile-prefix-map=$root=/usr/src/cxc-driver -ffile-prefix-map=$work=/usr/src/cxc"

record_host() {
  local dir=$1
  shift
  local id
  id=$(for bin in "$@"; do
    command -v "$bin" || exit 1
    sha256sum "$(command -v "$bin")" || exit 1
  done)
  if [[ -e "$dir/.cxc-host" && "$(cat "$dir/.cxc-host")" != "$id" ]]; then
    echo "Host compiler changed. Choose a fresh work tree." >&2
    exit 2
  fi
  printf '%s\n' "$id" > "$dir/.cxc-host"
}

build_memory() {
  local prefix=$1 compiler=$2 abi=$3 archiver=$4
  local out="$prefix/lib/gcc/$abi/17.0.0" obj="$work/cxrt-build/$abi" unit library
  local inc="$prefix/include/c++/17.0.0/cx"
  mkdir -p "$out" "$obj" "$inc"
  install -m 644 "$here/runtime/include/cx/"*.{hpp,cppm} "$inc/"
  (
    cd "$obj"
    for unit in memory string abi new startup integer host sync; do
      "$compiler" -std=c++29 -ffreestanding -nostdinc -fno-stack-protector -fno-exceptions \
        -fno-rtti -fno-builtin -fno-tree-loop-distribute-patterns -O2 \
        -c "$here/runtime/$unit.cpp" -o "$unit.o"
    done
    for library in cxc-freestanding cxabi cxrt; do
      local members
      case "$library" in
        cxc-freestanding) members=(memory.o string.o) ;;
        cxabi) members=(abi.o new.o startup.o) ;;
        cxrt) members=(integer.o host.o sync.o) ;;
      esac
      local tmp
      tmp=$(mktemp -d "$out/cxrt.XXXXXXXX")
      "$archiver" rcsD "$tmp/lib$library.a" "${members[@]}"
      mv "$tmp/lib$library.a" "$out/"
      rmdir "$tmp"
    done
  )
}
