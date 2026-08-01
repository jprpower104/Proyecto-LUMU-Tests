#!/bin/bash
# -4 forces IPv4 (avoids hanging on broken/absent IPv6 routes before
# falling back). --connect-timeout fails fast instead of hanging.
run() {
  for i in $(seq 1 "$2"); do
    curl -4 -s -o /dev/null --connect-timeout 3 --max-time 5 "$1"
  done
}

run http://connectivitycheck.gstatic.com/generate_204/     18 &
run http://httpforever.com/  25 &
run http://info.cern.ch/     43 &
run http://example.com/      10 &
run http://example.org/      11 &
run http://example.net/      21 &
run http://http.badssl.com/  35 &
run http://msftconnecttest.com/connecttest.txt/  43 &
run http://www.thelegacy.de/  65 &
wait
echo "done"
