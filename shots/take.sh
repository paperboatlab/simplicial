#!/usr/bin/env bash
# take.sh [<name>...]: takes the scenes beside this script (all, or those named) and moves the pictures into
# ../docs/shots/. In a shell that sourced a copy's env.sh. A scene that fails is named at the end; the rest are taken.
set -uo pipefail
: "${PBD_NAME:?first: . <docs-next-env>/copies/<name>/env.sh}"
here=$(cd "$(dirname "$0")" && pwd)
names=("$@")
[ ${#names[@]} -gt 0 ] || { names=("$here"/*.scene.toml); names=("${names[@]##*/}"); names=("${names[@]%.scene.toml}"); }
mkdir -p "$here/../docs/shots"
failed=()
for n in "${names[@]}"; do
  SECONDS=0
  if shots run "$here/$n.scene.toml" > /dev/null; then
    mv "$here/$n-light.webp" "$here/$n-dark.webp" "$here/../docs/shots/"
    # a scene with a line "# dark-for-both": the light theme hides the thing shown, so both themes get the dark picture
    ! grep -qx '# dark-for-both' "$here/$n.scene.toml" || cp "$here/../docs/shots/$n-dark.webp" "$here/../docs/shots/$n-light.webp"
    # a scene with a line "# chop-bottom 2" loses those pixel rows: what lies behind the window shows there
    r=$(sed -n 's/^# chop-bottom \([0-9]*\)$/\1/p' "$here/$n.scene.toml")
    [ -z "$r" ] || for f in "$here/../docs/shots/$n"-{light,dark}.webp; do
      magick "$f" -gravity south -chop "0x$r" +repage -define webp:lossless=true "$f.new.webp" && mv "$f.new.webp" "$f"
    done
    # a scene with a line "# corners 14" is a window cut at its border: clear what lies outside it
    r=$(sed -n 's/^# corners \([0-9]*\)$/\1/p' "$here/$n.scene.toml")
    [ -z "$r" ] || bash "$here/corners.sh" "$r" "$here/../docs/shots/$n-light.webp" "$here/../docs/shots/$n-dark.webp"
    echo "$n ${SECONDS}s  light $(du -k --apparent-size "$here/../docs/shots/$n-light.webp" | cut -f1) KB, dark $(du -k --apparent-size "$here/../docs/shots/$n-dark.webp" | cut -f1) KB"
  else
    failed+=("$n"); echo "$n FAILED after ${SECONDS}s"
  fi
done
[ ${#failed[@]} -eq 0 ] || { echo "failed: ${failed[*]}"; exit 1; }
