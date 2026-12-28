#!/bin/sh
# which classes of the stk, sndobj and labsound headers the bindings export
#
#   tools/class-coverage.sh [stk|sndobj|labsound ...]   default: all three
#
# qjsm loads the modules from QUICKJS_MODULE_PATH, else the installed ones.
#
#   bound    a header class exported by the module; `Name(object)` marks an
#            export that is not a class
#   unbound  a header class with no export
#   ignored  an internal class with no export, left out of the total
#   extra    an exported class with no header class of that name

root=$(dirname "$0")/..

[ $# -gt 0 ] || set -- stk sndobj labsound

for lib; do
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
    BEGIN { k = split(alias, p, " "); for(i = 1; i <= k; i++) { split(p[i], a, "="); as[a[1]] = a[2] }
      k = split(ignore, p, " "); for(i = 1; i <= k; i++) skip[p[i]] = 1 }
    $0 == "--" { dumped = 1; next }
    !dumped { header[++n] = $1; next }
    /^(class|object|function) / { name = $2; sub(/\(.*/, "", name); kind[name] = $1; order[++m] = name }
    function add(s, w) {
      if(length(line[s]) + length(w) > 76) { text[s] = text[s] line[s] "\n"; line[s] = "" }
      line[s] = line[s] "  " w
    }
    END {
      for(i = 1; i <= n; i++) {
        c = header[i]
        e = c in as ? as[c] : c
        if(e in kind) {
          used[e] = 1
          bound++
          add("bound", (e == c ? c : c "=" e) (kind[e] == "class" ? "" : "(" kind[e] ")"))
        } else if(c in skip) {
          ignored++
          add("ignored", c)
        } else
          add("unbound", c)
      }
      for(i = 1; i <= m; i++)
        if(kind[order[i]] == "class" && !(order[i] in used))
          add("extra", order[i])
      printf "== %s: %d of %d header classes bound\n", lib, bound, n - ignored
      split("bound unbound ignored extra", t, " ")
      for(i = 1; i <= 4; i++)
        if(line[t[i]] != "")
          printf "\n%s:\n%s%s\n", t[i], text[t[i]], line[t[i]]
      print ""
    }'
done
