#!/bin/sh
set -e

name="asapage"

build_args=""
while [ "$#" -gt 0 ]; do
  case "$1" in
    --) shift; break
    ;;
    *) build_args="$build_args $1"; shift
    ;;
  esac
done

./build.sh $build_args

cmd="./$name"
[ "$1" = "-gdb" ] && { shift; cmd="gdb --args ./$name"; }

echo "$cmd"
$cmd "$@"
