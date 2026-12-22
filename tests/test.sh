#!/usr/bin/env bash
set -euo pipefail
root=$PWD
bin=$PWD/$1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p reports
report=$PWD/reports/tests.csv
cd "$tmp"
mkdir logs reports incidents
ln -s "$root/scenarios" .
echo 'test,expected,actual,result' >"$report"
"${bin%/*}/unit-${bin##*/}" >>"$report"
check(){
 local verdict=PASS
 if [[ "$2" != "$3" ]]; then verdict=FAIL; fi
 echo "$1,$2,$3,$verdict" >>"$report"
}
run(){
 local rc=0
 "$bin" --fast "$@" >out || rc=$?
 check "run $*" 0 "$rc"
 awk -F, -v s="$*" '$1=="CHECK"{print s" t="$2" "$3","$4","$5","$6}' out >>"$report"
}
run --standard
cp logs/output.log baseline
cp logs/telemetry.csv trace
field(){ awk -F, -v t="$1" -v i="$2" 'NR==t+2{print $i}' trace; }
while read -r time col value; do check "standard t=$time field=$col" "$value" "$(field "$time" "$col")"; done <<EOF
0 15 CRUISE
0 3 40
10 3 90
15 25 2
16 26 1
17 3 90
17 25 6
20 11 18.20
20 12 1.82
20 5 0.000
20 20 0
25 24 18
30 20 1
35 4 20
39 4 20
40 4 90
45 19 1
50 19 0
55 15 STOPPED
65 15 CRUISE
70 13 2
70 14 0
EOF
check GPS 15 "$(awk -F, 'NR>1&&$1==(NR-2)*5&&sprintf("%.4f",12.934+$2*.0005)==$4&&sprintf("%.4f",77.534+$3*.0005)==$5{n++}END{print n}' logs/gps.csv)"
check PWM 71 "$(awk -F, 'NR>1&&$5>=0&&$5<=100{n++}END{print n}' trace)"
check OBD 1 "$(grep -c '0x0D=0.0 0x05=78 0x5B=' baseline)"
check denied 1 "$(grep -c 'Clear denied' baseline)"
for id in $("$bin" --list-incidents); do
 "$bin" --replay "$id" >>timeline
 "$bin" --export "$id" >/dev/null
 cat "reports/$id.csv" >>summary
done
check replay 1 "$(grep -c '20s BRAKE .*because collision risk' timeline)"
"$bin" --replay latest >latest
check "latest thermal recording" 1 "$(grep -c '55s STOPPED .*because battery overtemperature' latest)"
check "pre-event first tick" 39 "$(awk 'NR==2{print $1+0}' latest)"
check "post-event last tick" 60 "$(awk '/^ *[0-9]+s /{t=$1}END{print t+0}' latest)"
check "replay denial" 1 "$(grep -c 'Clear denied' latest)"
check "latest export" 1 "$(grep -c '^55,thermal' "$("$bin" --export latest)")"
check export 1 "$(grep -c '^55,thermal' summary)"
run --standard
check deterministic equal "$(cmp -s trace logs/telemetry.csv && echo equal)"
check rotation equal "$(cmp -s baseline logs/output.previous.log && echo equal)"
run --complete-route
check destination 7/7 "$(tail -1 logs/telemetry.csv | cut -d, -f13-14 | tr , /)"
run --battery 21
check low 30 "$(awk -F, '$1==3{print $4}' logs/telemetry.csv)"
for f in scenarios/*.csv; do
 [[ $f == scenarios/standard.csv ]] || run --scenario "$f"
done
invalid(){
 local rc=0
 "$bin" --fast "$@" >out 2>err || rc=$?
 check "invalid $*" 2 "$rc"
}
invalid --demo --standard
invalid --replay ../bad
invalid --battery 101
invalid --battery -1
invalid --unknown
invalid --standard --advanced
printf 'time,event,args\n1,block,8,0\n' >bad
invalid --scenario bad
printf 'time,event,args\n1,speed,,4\n' >empty
invalid --scenario empty
printf 'time,event,args\n0,speed,40\n1,expect,target,41\n' >wrong
rc=0
"$bin" --fast --scenario wrong >out || rc=$?
check "failed expectation exit" 1 "$rc"
printf 'time,event,args\n0,speed,40\n1,udp,0\n1,expect,udp,REJECTED\n' >udp
run --standard --scenario udp
"$bin" --standard >out &
parent=$!
sleep 0.4
children=$(cat /proc/$parent/task/$parent/children || true)
set -- $children
check "real-time workers" 2 "$#"
rc=0
"$bin" --fast --standard >second 2>err || rc=$?
check "concurrent drive refused" 1 "$rc"
kill -TERM "$parent" 2>/dev/null || true
rc=0
wait "$parent" || rc=$?
check "graceful termination" 143 "$rc"
remaining=0
for child in "$@"; do if [[ -e /proc/$child ]]; then remaining=$((remaining+1)); fi; done
check "unreaped workers" 0 "$remaining"
cat "$report"
awk -F, 'NR>1{if($4=="PASS")p++;else f++}END{printf "%d PASS / %d FAIL\n",p,f;exit(f>0)}' "$report"
