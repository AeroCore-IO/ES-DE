#!/usr/bin/env bash
# Validate the AeroCore theme assets against aerocore_theme_spec.tsv.
#
# Usage: tools/check_aerocore_theme.sh [dir ...]
# Defaults to themes/aerocore-es-de and resources/graphics next to this script.
# Directories with a theme.xml are checked against the "theme" rows of the spec,
# all other directories against the "graphics" rows.

set -u

script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
spec="$script_dir/aerocore_theme_spec.tsv"

if ! command -v xmlstarlet >/dev/null 2>&1; then
    echo "xmlstarlet is required" >&2
    exit 2
fi

if [ $# -eq 0 ]; then
    set -- "$script_dir/../themes/aerocore-es-de" "$script_dir/../resources/graphics"
fi

tmp_svg=$(mktemp)
trap 'rm -f "$tmp_svg"' EXIT

failures=0
fail() {
    echo "FAIL: $*"
    failures=$((failures + 1))
}

svg_select() {
    # svg_select <file> <xpath>
    xmlstarlet sel -t -m "$2" -v . -n "$1"
}

same_numbers() {
    awk -v a="$1" -v b="$2" 'BEGIN {
        gsub(/,/, " ", a); gsub(/,/, " ", b)
        na = split(a, x, " "); nb = split(b, y, " ")
        if (na != nb) exit 1
        for (i = 1; i <= na; i++) if (x[i] + 0 != y[i] + 0) exit 1
    }'
}

check_svg() {
    local file=$1 viewbox=$2 tint=$3 opaque=$4 allow_image=$5
    local name
    name=$(basename "$file")

    if [ "$allow_image" = "yes" ]; then
        # Drop embedded image payloads, which can exceed libxml2's attribute size limit.
        sed -E 's#(;base64,)[A-Za-z0-9+/=]+#\1#g' "$file" > "$tmp_svg"
        file=$tmp_svg
    fi

    if ! xmlstarlet val -q "$file" >/dev/null 2>&1; then
        fail "$name: invalid XML"
        return
    fi

    local actual
    actual=$(xmlstarlet sel -t -v '/*/@viewBox' "$file")
    if ! same_numbers "$actual" "$viewbox"; then
        fail "$name: viewBox '$actual' does not match '$viewbox'"
    fi

    if [ "$name" = "sky.svg" ]; then
        local aspect
        aspect=$(xmlstarlet sel -t -v '/*/@preserveAspectRatio' "$file")
        if [ "$aspect" != "none" ]; then
            fail "$name: preserveAspectRatio must be \"none\""
        fi
    fi

    local banned_expr='local-name()="filter" or local-name()="text" or local-name()="mask" or local-name()="foreignObject"'
    if [ "$allow_image" != "yes" ]; then
        banned_expr="$banned_expr or local-name()=\"image\""
    fi
    local banned
    banned=$(xmlstarlet sel -t -m "//*[$banned_expr]" -v 'local-name()' -n "$file" | sort -u | tr '\n' ' ')
    if [ -n "$banned" ]; then
        fail "$name: banned elements: $banned"
    fi
    if grep -Eq 'mix-blend-mode|filter[[:space:]]*:' "$file"; then
        fail "$name: banned style (mix-blend-mode or filter)"
    fi

    if [ "$tint" = "yes" ]; then
        local color
        while IFS= read -r color; do
            case "$(echo "$color" | tr 'A-Z' 'a-z')" in
                '#fff' | '#ffffff' | white | none | '') ;;
                *) fail "$name: tintable asset uses color '$color'" ;;
            esac
        done < <(svg_select "$file" '//@fill | //@stroke | //@stop-color')
        if grep -Eq 'style="[^"]*(fill|stroke|stop-color)' "$file"; then
            fail "$name: tintable asset must use presentation attributes instead of style"
        fi
    fi

    if [ "$opaque" = "no" ]; then
        local vw vh
        vw=$(echo "$viewbox" | awk '{print $3}')
        vh=$(echo "$viewbox" | awk '{print $4}')
        local rects
        rects=$(xmlstarlet sel -t -m '//*[local-name()="rect" and not(ancestor::*[local-name()="defs" or local-name()="clipPath"])]' \
            -v 'concat(@width, "|", @height, "|", @fill, "|", @fill-opacity, "|", @opacity)' -n "$file")
        local w h fill fo op
        while IFS='|' read -r w h fill fo op; do
            [ -z "$w" ] && continue
            [ "$fill" = "none" ] && continue
            if awk -v w="$w" -v h="$h" -v vw="$vw" -v vh="$vh" -v fo="${fo:-1}" -v op="${op:-1}" \
                'BEGIN { exit !((w == "100%" || w + 0 >= vw + 0) && (h == "100%" || h + 0 >= vh + 0) && fo + 0 >= 1 && op + 0 >= 1) }'; then
                fail "$name: opaque rect covers the whole viewBox"
            fi
        done <<< "$rects"
    fi
}

for dir in "$@"; do
    if [ ! -d "$dir" ]; then
        fail "$dir: directory not found"
        continue
    fi
    echo "Checking $dir"

    theme="$dir/theme.xml"
    dir_group=graphics
    [ -f "$theme" ] && dir_group=theme

    declare -A known=()
    while IFS=$'\t' read -r file dims tint opaque allow_image group; do
        file=${file%$'\r'}
        group=${group%$'\r'}
        case "$file" in '' | '#'*) continue ;; esac
        [ "${group:-theme}" = "$dir_group" ] || continue
        known[$file]=1
        local_path="$dir/$file"
        if [ ! -f "$local_path" ]; then
            fail "$file: missing"
            continue
        fi
        case "$file" in
            *.svg) check_svg "$local_path" "$dims" "$tint" "$opaque" "${allow_image:-no}" ;;
            *) fail "$file: unsupported asset type" ;;
        esac
    done < "$spec"

    if [ -f "$theme" ]; then
        if ! xmlstarlet val -q "$theme" >/dev/null 2>&1; then
            fail "theme.xml: invalid XML"
        else
            while IFS= read -r ref; do
                ref=${ref#./}
                if [ -z "${known[$ref]+x}" ]; then
                    fail "theme.xml: referenced asset '$ref' is not in the spec"
                fi
            done < <(xmlstarlet sel -t -m '//*[starts-with(normalize-space(text()), "./")]' -v 'normalize-space(text())' -n "$theme" | sort -u)
        fi
    fi
    unset known
done

if [ "$failures" -gt 0 ]; then
    echo "$failures check(s) failed"
    exit 1
fi
echo "OK"
