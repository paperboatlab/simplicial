#!/bin/sh
# usage: sh with_pch.sh <pch> <station dir> <compiler> <args...> -c <source> : compiles <source> with the precompiled
# paperboat/sdk.hpp (make_pch.sh's), so it isn't read again in every file of every station. The object is the same
# bytes either way. Where the header doesn't fit (other flags, another SDK or compiler) it compiles as without one, and
# says nothing. A file that doesn't include paperboat/sdk.hpp before anything else of its own is left as it is: read
# ahead of its lines, the header wouldn't see what they define.
pch=$1 station=$2
shift 2
for source; do :; done  # the last argument

# the first line of $1 that says anything, comments, #pragma once and <...> includes aside: "sdk" (it includes
# paperboat/sdk.hpp), the name of a header of its own that it includes, or "no"
first_of() {
  awk '
    comment { if (!sub(/^.*\*\//, "")) next; comment = 0 }
    { sub(/\/\/.*/, "") }
    /^[ \t]*\/\*/ { if (!sub(/^[ \t]*\/\*.*\*\//, "")) { comment = 1; next } }
    /^[ \t\r]*$/ || /^[ \t]*#[ \t]*pragma[ \t]+once/ { next }
    /^[ \t]*#[ \t]*include[ \t]*<paperboat\/sdk\.hpp>/ { print "sdk"; exit }
    /^[ \t]*#[ \t]*include[ \t]*</ { next }
    /^[ \t]*#[ \t]*include[ \t]*"/ { split($0, part, "\""); print part[2]; exit }
    { print "no"; exit }
  ' "$1"
}

file=$source
for _ in 1 2 3; do  # through its own headers, not far
  first=$(first_of "$file")
  case $first in sdk | no | '') break ;; esac
  dir=$(dirname "$file")
  [ -f "$dir/$first" ] || dir=$station
  [ -f "$dir/$first" ] || break
  file=$dir/$first
done

if [ "$first" = sdk ] && log=$(mktemp); then
  if "$@" -Xclang -include-pch -Xclang "$pch" 2>"$log"; then
    cat "$log" >&2
    rm -f "$log"
    exit 0
  fi
  rm -f "$log"  # whatever it was, the compile without the header says it
fi
exec "$@"
