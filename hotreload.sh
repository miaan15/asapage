#!/bin/sh
set -e

checkpoint_dir="_engine/checkpoint"

checkpoint_name=$(ls -t "$checkpoint_dir" 2>/dev/null | head -n 1)
if [ -z "$checkpoint_name" ] || [ ! -f "$checkpoint_dir/$checkpoint_name" ]; then
  echo "hotreload: no checkpoint found, running normally"
  exec ./run.sh "$@"
fi

echo "hotreload: trying [$checkpoint_name]"
exec ./run.sh -- "$@" "$checkpoint_name"
