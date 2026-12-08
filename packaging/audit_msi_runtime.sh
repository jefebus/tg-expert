#!/usr/bin/env bash
# Lists the MSYS2 packages that the files of the MSI come from, and their
# licence texts: the two TSV files that collect_msi_notices.sh reads.
#
# From the UCRT64 shell, after building the program:
#   bash packaging/make_msi_resources.sh
#   bash packaging/audit_msi_runtime.sh output-dir     (takes some minutes)
#   bash packaging/collect_msi_notices.sh output-dir
# The last one leaves the catalogue in a temporary folder, to compare with
# packaging/third-party. The packages of FFTW and GStreamer have no licence
# texts (MISSING_TEXT): those in the repository come from their sources.
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 ]]; then
    echo "Usage: $0 output-dir [resources-dir]" >&2
    exit 2
fi

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.."; pwd)
out=$1
resources=${2:-$root/msi-resources}
prefix=${MINGW_PREFIX:?Run this script from the UCRT64 shell}

[[ -d "$resources" ]] || {
    echo "Error: $resources not found, run make_msi_resources.sh first" >&2
    exit 1
}
for exe in tg-expert.exe tg-expert-cli.exe; do
    [[ -f "$root/$exe" ]] || { echo "Error: $exe not found, run make first" >&2; exit 1; }
done

mkdir -p -- "$out"
packages="$out/windows-package-licenses.tsv"
manifest="$out/windows-runtime-manifest.tsv"

# The files in MSYS2: make_msi_resources.sh copies those of bin/ to the root of
# the resources, and make_msi.sh adds the DLLs of the programs that are missing
mapfile -t files < <(
    {
        (cd "$resources"; find . -type f) | sed -e 's|^\./||' -e '/\//!s|^|bin/|'
        for exe in tg-expert.exe tg-expert-cli.exe; do
            ldd "$root/$exe" | sed -n "s|.*=> .*${prefix##*/}/\(bin/[^ ]*\.dll\).*|\1|Ip"
        done
    } | sort -u
)
[[ ${#files[@]} -gt 0 ]] || { echo "Error: no files in $resources" >&2; exit 1; }

# pacman fails if any file has no owner (the caches made on installation)
declare -A owner
while read -r path pkg version; do
    owner[$path]="$pkg"$'\t'"$version"
done < <(
    { LC_ALL=C pacman -Qo -- "${files[@]/#/$prefix/}" 2>/dev/null || true; } |
        sed -n 's/^\(.*\) is owned by \([^ ]*\) \([^ ]*\)$/\1 \2 \3/p'
)
[[ ${#owner[@]} -gt 0 ]] || { echo "Error: pacman found no owner for any file" >&2; exit 1; }

# collect_msi_notices.sh reports the files whose sixth column is not OK
{
    printf 'file\tsource\tpackage\tversion\tlicense\tstatus\n'
    for file in "${files[@]}"; do
        src="$prefix/$file"
        if [[ -n "${owner[$src]:-}" ]]; then
            printf '%s\t%s\t%s\t-\tOK\n' "$file" "$src" "${owner[$src]}"
        else
            printf '%s\t%s\t-\t-\t-\tNO_OWNER\n' "$file" "$src"
        fi
    done
} > "$manifest"

{
    printf 'package\tversion\tlicense\tpaths\n'
    printf '%s\n' "${owner[@]}" | sort -u | while IFS=$'\t' read -r pkg version; do
        license=$(LC_ALL=C pacman -Qi -- "$pkg" | sed -n 's/^Licenses *: //p')
        paths=$(pacman -Qql -- "$pkg" | sed -n '/\/share\/licenses\/.*[^/]$/p' | paste -sd ';')
        printf '%s\t%s\t%s\t%s\n' "$pkg" "$version" "$license" "${paths:--}"
    done
} > "$packages"

echo "${#files[@]} files from $(($(wc -l < "$packages") - 1)) packages, listed in: $out"
