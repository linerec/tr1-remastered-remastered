#!/bin/bash
# look.sh NAME URLREST SECONDS : one run with the split of both processes near its end
cd ~/kc_iphone; (./wk "http://127.0.0.1:8797/$2" $3 390 750 3 > run_$1.log 2>&1 &); sleep $(( $3 - 3 ))
for k in WebContent GPU; do P=$(ps axo pid,rss,comm | grep "WebKit.$k" | sort -k2 -n -r | head -1 | awk '{print $1}'); echo "-- $k"; footprint -p $P 2>/dev/null | sed -n 2,16p | cut -c1-110; done
sleep 5; tail -2 run_$1.log | cut -c1-300; cp shot.jpg shot_$1.jpg
