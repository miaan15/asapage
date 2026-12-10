#!/bin/sh

raylib_repo="https://github.com/raysan5/raylib.git"
raylib_ver="6.2"
raylib_dir="raylib"
raylib_lib="$raylib_dir/src/libraylib.a"

clean=

for opt do
  case "$opt" in
  --clean)
    clean=yes
  ;;
  *)
    echo "hel nah, something wrong about your opts"
    exit 1
  ;;
  esac
done

config() {
  # raylib
  echo "Doing raylib..."
  ok_raylib=1

  if [ ! -e "$raylib_dir" ]; then
    echo "Cloning raylib $raylib_ver..."
    if ! ( git clone --depth=1 --branch "$raylib_ver" "$raylib_repo" "$raylib_dir" ); then
      ok_raylib=
    fi
  fi

  if [ -n "$ok_raylib" ] && [ ! -e "$raylib_lib" ]; then
    echo "Building raylib..."
    if ! ( make -C "$raylib_dir/src" PLATFORM=PLATFORM_DESKTOP GRAPHICS=GRAPHICS_API_OPENGL_43 CUSTOM_CFLAGS="-DSUPPORT_FILEFORMAT_JPG=1" ); then
      ok_raylib=
    fi
  fi

  if [ -n "$ok_raylib" ]; then
    echo "Ok raylib"
  else
    echo "Error while doing raylib"
    exit 1
  fi

  # clangd
  if [ ! -e ".clangd" ]; then
    echo "Generating .clangd..."

    abs_dir="$(pwd -W 2>/dev/null || pwd)"
    abs_raylib_dir="$(cd "$raylib_dir" && pwd -W 2>/dev/null || pwd)"

    cat > .clangd <<EOF
CompileFlags:
  Add:
    - -xc
    - -std=c99
    - -I
    - $abs_raylib_dir/src
    - -I
    - $abs_dir/src
    - -D
    - WIN32_LEAN_AND_MEAN
    - -D
    - NOGDI
    - -D
    - NOUSER
    - '-D_PROJECT_DIR="$abs_dir"'
EOF
  fi
  echo "Ok .clangd"

  echo "Ok Config"
  exit 0
}

clean() {
  echo "Cleaning..."

  # raylib
  if [ -e "$raylib_dir" ]; then
    make -C "$raylib_dir/src" clean
  fi

  # clangd
  rm -f .clangd

  echo "Ok cleaning..."

  exit 0
}

if [ -n "$clean" ]; then
  clean
fi

config
