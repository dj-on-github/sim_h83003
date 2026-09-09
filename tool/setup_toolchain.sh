#!/bin/sh
# Build the H8/300H cross toolchain and fetch the Dart SDK, so that a fresh
# checkout can not only build the reconstruction but VERIFY it.
#
#   tool/setup_toolchain.sh [--install-deps]
#
# Nothing here is required to read the sources. It is required to run
# `make` in bernina_artista180/*/application and `dart run
# tool/compare_routines.dart`, which is the only thing that proves the
# reconstruction matches the original.
#
# What gets installed, and why that and not something else:
#
#   binutils 2.44 and gcc 14.2.0, target h8300-elf, into $H8_PREFIX
#       No distribution ships an h8300-elf toolchain any more -- Debian's
#       gcc-h8300-hms was dropped years ago -- so it is built from source.
#       The configure flags are the ones the tree was built with; changing
#       them changes the code generation and therefore the comparison.
#
#   Flutter, into $FLUTTER_DIR, if `dart` is not already on PATH
#       pubspec.yaml depends on the flutter SDK, so `dart pub get` cannot
#       resolve this package without it. The harness itself imports only
#       dart:* and package:sim_h83003/*, but the resolution still needs
#       Flutter present.
#
# Re-running is cheap: each step is skipped if its output is already there.
#
#   --install-deps   install the host build prerequisites with apt-get or
#                    brew. Off by default, because it needs root and
#                    because a script that installs packages behind your
#                    back is a bad neighbour. Without it, a missing
#                    prerequisite is reported and the script stops.
#
# Environment:
#   H8_PREFIX    where the cross toolchain goes   (default $HOME/opt/h8300-elf)
#   H8_BUILD     scratch build directory         (default $TMPDIR/h8-toolchain)
#   FLUTTER_DIR  where Flutter goes              (default $HOME/flutter-sdk/flutter)
#   JOBS         parallel make jobs              (default: all cores)

set -e

BINUTILS_VERSION=2.44
GCC_VERSION=14.2.0

H8_PREFIX=${H8_PREFIX:-$HOME/opt/h8300-elf}
H8_BUILD=${H8_BUILD:-${TMPDIR:-/tmp}/h8-toolchain}
FLUTTER_DIR=${FLUTTER_DIR:-$HOME/flutter-sdk/flutter}
INSTALL_DEPS=no

for arg in "$@"; do
  case "$arg" in
    --install-deps) INSTALL_DEPS=yes ;;
    -h|--help) sed -n '2,45p' "$0"; exit 0 ;;
    *) echo "$0: unknown argument $arg" >&2; exit 2 ;;
  esac
done

if [ -z "$JOBS" ]; then
  JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)
fi

say() { printf '\n==> %s\n' "$1"; }

# ---- host prerequisites ---------------------------------------------------
#
# gcc's build wants a C++ compiler, make, and the usual text tools;
# download_prerequisites wants a fetcher and tar. Everything is checked
# before anything is downloaded, so a missing tool costs seconds rather
# than half an hour.

missing=
for t in make tar; do
  command -v "$t" >/dev/null 2>&1 || missing="$missing $t"
done
command -v curl >/dev/null 2>&1 || command -v wget >/dev/null 2>&1 ||
  missing="$missing curl-or-wget"
command -v c++ >/dev/null 2>&1 || command -v g++ >/dev/null 2>&1 ||
  missing="$missing a-C++-compiler"
command -v python3 >/dev/null 2>&1 || missing="$missing python3"

if [ -n "$missing" ]; then
  if [ "$INSTALL_DEPS" = yes ] && command -v apt-get >/dev/null 2>&1; then
    say "installing host prerequisites with apt-get"
    ${SUDO:-sudo} apt-get update
    ${SUDO:-sudo} apt-get install -y build-essential curl texinfo bison flex \
        libgmp-dev libmpfr-dev libmpc-dev python3 git xz-utils unzip
  elif [ "$INSTALL_DEPS" = yes ] && command -v brew >/dev/null 2>&1; then
    say "installing host prerequisites with brew"
    brew install gmp mpfr libmpc texinfo bison flex
  else
    echo "missing host tools:$missing" >&2
    echo "install them, or re-run with --install-deps" >&2
    exit 1
  fi
fi

fetch() {  # fetch <url> <file>
  [ -f "$2" ] && return 0
  say "downloading $(basename "$2")"
  if command -v curl >/dev/null 2>&1; then
    curl -fL --retry 3 -o "$2.part" "$1"
  else
    wget -O "$2.part" "$1"
  fi
  mv "$2.part" "$2"
}

# ---- the cross toolchain --------------------------------------------------

if "$H8_PREFIX/bin/h8300-elf-gcc" --version 2>/dev/null |
     head -1 | grep -q "$GCC_VERSION"; then
  say "h8300-elf-gcc $GCC_VERSION already in $H8_PREFIX -- skipping"
else
  mkdir -p "$H8_BUILD"
  cd "$H8_BUILD"

  # No checksums are pinned here. They would have to be transcribed by
  # hand, and a wrong one is worse than none: it fails a good download and
  # teaches you to ignore the check. The transport is HTTPS to ftp.gnu.org;
  # if you want more than that, verify the .sig files yourself.
  fetch "https://ftp.gnu.org/gnu/binutils/binutils-$BINUTILS_VERSION.tar.xz" \
        "binutils-$BINUTILS_VERSION.tar.xz"
  fetch "https://ftp.gnu.org/gnu/gcc/gcc-$GCC_VERSION/gcc-$GCC_VERSION.tar.xz" \
        "gcc-$GCC_VERSION.tar.xz"

  [ -d "binutils-$BINUTILS_VERSION" ] ||
    { say "unpacking binutils"; tar xf "binutils-$BINUTILS_VERSION.tar.xz"; }
  [ -d "gcc-$GCC_VERSION" ] ||
    { say "unpacking gcc"; tar xf "gcc-$GCC_VERSION.tar.xz"; }

  if ! "$H8_PREFIX/bin/h8300-elf-ld" --version >/dev/null 2>&1; then
    say "building binutils $BINUTILS_VERSION for h8300-elf"
    mkdir -p build-binutils
    cd build-binutils
    ../"binutils-$BINUTILS_VERSION"/configure \
        --target=h8300-elf --prefix="$H8_PREFIX" --disable-nls
    make -j"$JOBS"
    make install
    cd ..
  fi

  # gmp, mpfr and mpc come from gcc's own script rather than from the host,
  # so the build does not depend on whatever the package manager happens to
  # have. That is the one deliberate difference from how the tree was
  # originally built, which used homebrew's copies.
  if [ ! -d "gcc-$GCC_VERSION/gmp" ]; then
    say "downloading gcc's prerequisites"
    ( cd "gcc-$GCC_VERSION" && ./contrib/download_prerequisites )
  fi

  say "building gcc $GCC_VERSION for h8300-elf (this is the long part)"
  mkdir -p build-gcc
  cd build-gcc
  PATH="$H8_PREFIX/bin:$PATH" \
  ../"gcc-$GCC_VERSION"/configure \
      --target=h8300-elf --prefix="$H8_PREFIX" --disable-nls \
      --enable-languages=c --without-headers --with-newlib \
      --disable-libssp --disable-libquadmath --disable-threads \
      --disable-shared --with-system-zlib
  PATH="$H8_PREFIX/bin:$PATH" make -j"$JOBS" all-gcc
  PATH="$H8_PREFIX/bin:$PATH" make -j"$JOBS" all-target-libgcc
  PATH="$H8_PREFIX/bin:$PATH" make install-gcc install-target-libgcc
  cd ..
fi

# libgcc is not optional: the application Makefiles name -lgcc for the
# 32-bit divide and the floating point the H8 has no instruction for.
if [ ! -f "$H8_PREFIX/lib/gcc/h8300-elf/$GCC_VERSION/libgcc.a" ] &&
   ! find "$H8_PREFIX" -name libgcc.a -print -quit | grep -q .; then
  echo "libgcc.a was not installed -- the application will not link" >&2
  exit 1
fi

# ---- Dart, by way of Flutter ---------------------------------------------

if command -v dart >/dev/null 2>&1; then
  say "dart already on PATH: $(command -v dart)"
elif [ -x "$FLUTTER_DIR/bin/dart" ]; then
  say "flutter already in $FLUTTER_DIR"
else
  say "cloning Flutter stable into $FLUTTER_DIR"
  command -v git >/dev/null 2>&1 || { echo "git is needed for Flutter" >&2; exit 1; }
  mkdir -p "$(dirname "$FLUTTER_DIR")"
  git clone --depth 1 -b stable https://github.com/flutter/flutter.git "$FLUTTER_DIR"
  "$FLUTTER_DIR/bin/flutter" --version
fi

# ---- resolve the package -------------------------------------------------

REPO=$(cd "$(dirname "$0")/.." && pwd)
if [ -f "$REPO/pubspec.yaml" ]; then
  say "resolving dart packages"
  DART=$(command -v dart || echo "$FLUTTER_DIR/bin/dart")
  ( cd "$REPO" && "$DART" pub get )
fi

say "done"
cat <<EOF

Put the cross toolchain on your PATH:

    export PATH="$H8_PREFIX/bin:\$PATH"

and Flutter's, if it was not there already:

    export PATH="$FLUTTER_DIR/bin:\$PATH"

Then, from $REPO:

    cd bernina_artista180/EmbroideryModule/application && make
    cd ../.. && ./EmbroideryModule/application/mergeapp \\
        -a EmbroideryModule/application/app_low.bin \\
        -c EmbroideryModule/application/app_code.bin \\
        -m EmbroideryModule/MemoryDump-EmbroideryModule-*.bin \\
        -o /tmp/emb_merged.bin
    dart run ../tool/compare_routines.dart \\
        EmbroideryModule/application/frame_routines.json

which should report every case passing.
EOF
