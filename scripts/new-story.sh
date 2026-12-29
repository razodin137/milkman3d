#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 2 ]; then
  echo "usage: $0 <destination> <StoryClass> [Title]" >&2
  exit 2
fi

engine_dir="$(cd "$(dirname "$0")/.." && pwd)"
destination="$1"
class_name="$2"
title="${3:-$class_name}"

if [ -e "$destination" ]; then
  echo "destination already exists: $destination" >&2
  exit 1
fi

mkdir -p "$destination"
cp -R "$engine_dir/templates/story/." "$destination/"

# Point the copied project at this engine checkout and rename the template symbols.
sed -i "s|^MINI3D_DIR ?= .*|MINI3D_DIR ?= $engine_dir|" "$destination/Makefile"
for file in "$destination"/src/*; do
  sed -i "s/MyStory/$class_name/g; s/My Story/$title/g; s/A MINI3D STORY/$title/g" "$file"
done

echo "Created $destination"
echo "Next: cd $destination && make && make play"
