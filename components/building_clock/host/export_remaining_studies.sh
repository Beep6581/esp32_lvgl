#!/usr/bin/env bash
# Repository-local, host-only review export. Run from the repository root.
set -euo pipefail
destination="${1:-build/animation_review/remaining_review}"
if [[ $# -gt 0 ]]; then shift; fi
if [[ "$destination" != build/* || "$destination" == *..* ]]; then
    echo "Choose an output directory below repository-local build/." >&2
    exit 1
fi
if [[ "$(realpath -m -- "$destination")" != "$PWD/build/"* ]]; then
    echo "Output must resolve inside this repository's build/ directory." >&2
    exit 1
fi
mode=--remaining-studies
review_only=""
keep_png=false
for argument in "$@"; do
    case "$argument" in
        --followup) mode=--followup-studies ;;
        --selected) mode=--selected-work-studies ;;
        --keep-png) keep_png=true ;;
        *)
            if [[ "$argument" =~ ^[A-Z][0-9]+$ && -z "$review_only" ]]; then
                review_only="$argument"
            else
                echo "Usage: $0 [build/DIR] [--followup|--selected] [ID] [--keep-png]" >&2
                exit 1
            fi
            ;;
    esac
done
mkdir -p "$destination"
frame_directory="$(mktemp -d "$destination/.frames.XXXXXX")"
cleanup() { rm -rf -- "$frame_directory"; }
trap cleanup EXIT
study_arguments=("$mode" "$frame_directory")
if [[ -n "$review_only" ]]; then study_arguments+=("$review_only"); fi
SDL_VIDEODRIVER=dummy build/building_clock_viewer/building_clock_break_animation_tests \
    "${study_arguments[@]}"
while IFS=$'\t' read -r review_id title duration; do
    ffmpeg -nostdin -v error -framerate 25 -i "$frame_directory/${review_id}_%03d.png" \
        -filter_complex '[0:v]split[a][b];[a]palettegen=stats_mode=diff[p];[b][p]paletteuse=dither=none' \
        -loop 0 -y "$frame_directory/$review_id.gif"
    mv -- "$frame_directory/$review_id.gif" "$destination/$review_id.gif"
    if $keep_png; then
        for frame in "$frame_directory/${review_id}_"*.png; do
            mv -- "$frame" "$destination/"
        done
    fi
    echo "$review_id GIF ready ($duration ms): $title"
done < "$frame_directory/manifest.tsv"
cp -- "$frame_directory/index.html" "$frame_directory/manifest.tsv" "$destination/"
echo "Gallery: $destination/index.html"
