#!/bin/sh
# which classes of the stk, sndobj and labsound headers the bindings export
#
# qjsm loads the modules from QUICKJS_MODULE_PATH, else the installed ones.
# `--help` lists the options and what each status means.

usage() {
  cat <<EOF
Usage: ${0##*/} [options] [stk|sndobj|labsound ...]

Lists which header classes of the libraries (default: all three) the
bindings export.

  bound    a header class exported by the module
  unbound  a header class with no export
  ignored  an internal class with no export, left out of the total
  extra    an exported class with no header class of that name

Options:
  -f, --format FMT  text (default), tsv, md or json
  -o, --only LIST   only these statuses, comma separated: -o unbound,extra
  -s, --summary     only the counts, one line per library
  -w, --width N     line width of the text format (default 78)
  -h, --help        this help

In the text format \`Name(object)\` marks an export that is not a class and
\`Name=Other\` a class exported under another name.

tsv columns: library, status, header class, export name, export kind; "-"
where there is none. With --summary: library, bound, total, ignored, extra.
EOF
}

die() {
  echo "${0##*/}: $*" >&2
  exit 2
}

root=$(dirname "$0")/..
format=text only=bound,unbound,ignored,extra summary=0 width=78 libs=

while [ $# -gt 0 ]; do
  case $1 in
    --*=*) opt=${1%%=*} val=${1#*=}; shift; set -- "$opt" "$val" "$@"; continue ;;
    -[fow]?*) opt=${1%"${1#-?}"} val=${1#-?}; shift; set -- "$opt" "$val" "$@"; continue ;;
    -f | --format) [ $# -gt 1 ] || die "$1 needs a value"; format=$2; shift ;;
    -o | --only) [ $# -gt 1 ] || die "$1 needs a value"; only=$2; shift ;;
    -w | --width) [ $# -gt 1 ] || die "$1 needs a value"; width=$2; shift ;;
    -s | --summary) summary=1 ;;
    -h | --help) usage; exit 0 ;;
    -*) die "unknown option '$1', see --help" ;;
    stk | sndobj | labsound) libs="$libs $1" ;;
    *) die "unknown library '$1'" ;;
  esac
  shift
done

case $format in text | tsv | md | json) ;; *) die "unknown format '$format'" ;; esac
case $width in '' | *[!0-9]*) die "width '$width' is not a number" ;; esac
for s in $(echo "$only" | tr , ' '); do
  case $s in bound | unbound | ignored | extra) ;; *) die "unknown status '$s'" ;; esac
done

# prints one tsv record per class of library $1
collect() {
  lib=$1
  case $lib in
    stk)
      dir=third_party/stk/include alias=
      # threads, sockets, audio/midi backends and error types
      ignore='Mutex Thread Socket TcpClient TcpServer UdpSocket RtApi S24
        MidiApi MidiInApi MidiOutApi StkError RtMidiError'
      ;;
    sndobj)
      dir=third_party/sndobj/include/SndObj alias=
      ignore='SndThread SndRTThread'
      ;;
    labsound)
      dir=third_party/LabSound/include/LabSound
      # header class=export name
      alias='AudioBus=AudioBuffer SampledAudioNode=AudioBufferSourceNode'
      # locks, queues and helpers of the render thread
      ignore='ContextGraphLock ContextRenderLock ConcurrentQueue RingBufferT
        UniformRandomGenerator'
      ;;
    *) echo "$0: unknown library '$lib'" >&2; exit 2 ;;
  esac

  headers=$(grep -rh '^class\b' "$root/$dir" |
    sed '/;[[:space:]]*$/d; s/RT[A-Z_]*_DLL_PUBLIC//; s/^class[[:space:]]*//; s/[^A-Za-z0-9_].*//' |
    sort -u)
  [ -n "$headers" ] || { echo "$0: no classes found in $dir" >&2; exit 1; }

  dump=$(qjs-ffi-describe.sh -r qjsm "$lib") || { echo "$0: cannot describe module '$lib'" >&2; exit 1; }

  # a `--` line separates the header names from the dump
  { echo "$headers"; echo --; echo "$dump"; } | awk -v lib="$lib" -v alias="$alias" -v ignore="$(echo $ignore)" '
    BEGIN {
      OFS = "\t"
      k = split(alias, p, " "); for(i = 1; i <= k; i++) { split(p[i], a, "="); as[a[1]] = a[2] }
      k = split(ignore, p, " "); for(i = 1; i <= k; i++) skip[p[i]] = 1
    }
    $0 == "--" { dumped = 1; next }
    !dumped { header[++n] = $1; next }
    /^(class|object|function) / { name = $2; sub(/\(.*/, "", name); kind[name] = $1; order[++m] = name }
    END {
      for(i = 1; i <= n; i++) {
        c = header[i]
        e = c in as ? as[c] : c
        if(e in kind) {
          used[e] = 1
          print lib, "bound", c, e, kind[e]
        } else
          print lib, c in skip ? "ignored" : "unbound", c, "-", "-"
      }
      for(i = 1; i <= m; i++)
        if(kind[order[i]] == "class" && !(order[i] in used))
          print lib, "extra", "-", order[i], "class"
    }'
}

records=$(for lib in ${libs:-stk sndobj labsound}; do collect "$lib" || exit 1; done) || exit 1

echo "$records" | awk -F '\t' -v format="$format" -v only="$only" -v summary="$summary" -v width="$width" '
  BEGIN {
    split("bound unbound ignored extra", status, " ")
    k = split(only, p, ","); for(i = 1; i <= k; i++) want[p[i]] = 1
  }
  {
    if(!($1 in seen)) { seen[$1] = 1; libs[++nl] = $1 }
    r = ++count[$1, $2]
    rec[$1, $2, r] = $0
  }

  # the name of record r as the text and md formats show it
  function label(r, f) {
    split(r, f, "\t")
    if(f[2] == "extra") return f[4]
    if(f[2] != "bound") return f[3]
    return (f[3] == f[4] ? f[3] : f[3] "=" f[4]) (f[5] == "class" ? "" : "(" f[5] ")")
  }

  # a field of a record as a json value
  function str(s) { return s == "-" ? "null" : "\"" s "\"" }

  function names(l, s,  i, line, w) {
    for(i = 1; i <= count[l, s]; i++) {
      w = label(rec[l, s, i])
      if(line != "" && length(line) + length(w) + 2 > width) { print line; line = "" }
      line = line "  " w
    }
    print line
  }

  function json(l, b, t, ig, ex, first,  x, i, f, sep) {
    printf "%s\n  {\"library\": \"%s\", \"bound\": %d, \"total\": %d", first ? "" : ",", l, b, t
    printf ", \"ignored\": %d, \"extra\": %d", ig, ex
    if(!summary) {
      printf ", \"classes\": ["
      for(x = 1; x <= 4; x++) if(status[x] in want)
        for(i = 1; i <= count[l, status[x]]; i++) {
          split(rec[l, status[x], i], f, "\t")
          printf "%s\n    {\"status\": \"%s\", \"class\": %s", sep, f[2], str(f[3])
          printf ", \"export\": %s, \"kind\": %s}", str(f[4]), str(f[5])
          sep = ","
        }
      printf "]"
    }
    printf "}"
  }

  END {
    if(format == "json") printf "["
    if(format == "md" && summary) print "| library | bound | total | ignored | extra |\n|---|---|---|---|---|"

    for(j = 1; j <= nl; j++) {
      l = libs[j]
      b = count[l, "bound"] + 0; t = b + count[l, "unbound"]
      ig = count[l, "ignored"] + 0; ex = count[l, "extra"] + 0

      if(format == "json") { json(l, b, t, ig, ex, j == 1); continue }

      if(summary) {
        if(format == "tsv") printf "%s\t%d\t%d\t%d\t%d\n", l, b, t, ig, ex
        else if(format == "md") printf "| %s | %d | %d | %d | %d |\n", l, b, t, ig, ex
        else printf "%s: %d of %d header classes bound, %d ignored, %d extra\n", l, b, t, ig, ex
        continue
      }

      if(format == "text") printf "== %s: %d of %d header classes bound\n", l, b, t
      if(format == "md") printf "## %s: %d of %d header classes bound\n", l, b, t

      for(x = 1; x <= 4; x++) {
        s = status[x]
        if(!(s in want) || !count[l, s]) continue
        if(format == "tsv")
          for(i = 1; i <= count[l, s]; i++) print rec[l, s, i]
        else if(format == "md") {
          printf "\n### %s\n\n", s
          for(i = 1; i <= count[l, s]; i++) printf "- `%s`\n", label(rec[l, s, i])
        } else {
          printf "\n%s:\n", s
          names(l, s)
        }
      }
      if(format != "tsv") print ""
    }
    if(format == "json") print "\n]"
  }'
