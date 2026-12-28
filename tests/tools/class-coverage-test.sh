#!/bin/sh
# tools/class-coverage.sh sorts known classes into the right lists

script=$(dirname "$0")/../../tools/class-coverage.sh
command -v qjs-ffi-describe.sh >/dev/null || { echo "skip: no qjs-ffi-describe.sh"; exit 0; }

out=$("$script") || exit 1

# names of one list of one library, one per line
section() {
  echo "$out" | awk -v lib="$1:" -v list="$2:" '
    /^== / { l = $2; s = "" }
    /^[a-z]+:$/ { s = $1; next }
    l == lib && s == list { for(i = 1; i <= NF; i++) print $i }'
}

fail=0
expect() {
  section "$1" "$2" | grep -qxF "$3" || { echo "FAIL: $3 not in $1 $2"; fail=1; }
}

expect stk bound ADSR
expect stk unbound Instrmnt
expect stk extra TwinTDrum
expect sndobj bound SndObj
expect sndobj unbound FIR
expect labsound bound AudioBus=AudioBuffer
expect labsound bound SampledAudioNode=AudioBufferSourceNode
expect labsound unbound PannerNode
expect labsound extra OfflineAudioContext
expect stk ignored Mutex
expect sndobj ignored SndThread
expect labsound ignored ContextRenderLock
section stk unbound | grep -qxF Mutex && { echo "FAIL: Mutex still unbound"; fail=1; }

check() {
  [ "$2" = "$3" ] || { echo "FAIL: $1: got '$2', want '$3'"; fail=1; }
}

"$script" --help | grep -q '^Usage:' || { echo "FAIL: no usage"; fail=1; }
tab=$(printf '\t')
check tsv "$("$script" -f tsv sndobj | grep "${tab}FIR${tab}")" "sndobj${tab}unbound${tab}FIR${tab}-${tab}-${tab}third_party/sndobj/include/SndObj/Fir.h"
check only "$("$script" --format=tsv -oextra labsound | cut -f2 | sort -u)" extra
check summary "$("$script" -s | wc -l)" 3
check md "$("$script" -f md -s stk | tail -1 | cut -c1-8)" "| stk | "
check plain "$("$script" -o unbound stk | grep -cv '^stk\.[A-Za-z0-9_]*$')" 0
check plain-first "$("$script" -o unbound stk | head -1)" stk.FileRead
check header "$("$script" -o unbound -p header stk | head -1)" third_party/stk/include/FileRead.h
check both "$("$script" -o unbound --print=both stk | head -1)" third_party/stk/include/FileRead.h:stk.FileRead
check two-headers "$("$script" -o unbound -pheader sndobj | grep -c '/FFT')" 2
check modules "$("$script" -o bound stk labsound sndobj | cut -d. -f1 | uniq | tr '\n' ' ')" "stk labsound sndobj "
check export-name "$("$script" -o bound labsound | grep -c '^labsound\.AudioBuffer$')" 1
check header-name "$("$script" -o bound labsound | grep -c 'AudioBus')" 0
check unique "$("$script" -o unbound -p header stk | sort | uniq -d | wc -l)" 0
if command -v python3 >/dev/null; then
  "$script" -f json | python3 -c 'import json,sys; json.load(sys.stdin)' || { echo "FAIL: bad json"; fail=1; }
fi
for bad in -x -fxml -onone -pfoo; do
  "$script" "$bad" 2>/dev/null && { echo "FAIL: $bad accepted"; fail=1; }
done

"$script" nosuchlib 2>/dev/null && { echo "FAIL: unknown library accepted"; fail=1; }
exit $fail
