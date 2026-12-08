#!/bin/sh
set -e

cc="gcc"

raylib_dir="raylib"
raylib_lib="$raylib_dir/src/libraylib.a"

name="asapage"
main_src="main.c"
src_dir="src"

for opt do
  case "$opt" in
  --help|-h)
    "$cc" --help
    exit 0
  ;;
  *)
  ;;
  esac
done

project_dir="$(pwd -W 2>/dev/null || pwd)"

cflags="-std=c99 -fgnu89-inline $@ -I$src_dir -I$raylib_dir/src -D_PROJECT_DIR=\"$project_dir\""
ldflags="$raylib_lib"

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*|Windows_NT)
    name="$name.exe"
    ldflags="$ldflags -lopengl32 -lgdi32 -lwinmm"
  ;;
  Darwin*)
    ldflags="$ldflags -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -lm"
  ;;
  *)
    ldflags="$ldflags -lGL -lm -lpthread -ldl -lrt -lX11"
  ;;
esac

cmd="$cc $cflags -o $name $main_src $ldflags"

echo "$cmd"
$cmd