#!/bin/bash
# heartbeat: one line every 60 s while the phase-A queue runs.
# gives the operator a cheap "is a leg ALIVE" trail next to overnight.out
cd /home/william-ament/Documents/Quantum2 || exit 1
while true; do
  q=$(pgrep -fc 'hetero_overnight.py' 2>/dev/null); q=${q:-0}
  d=$(pgrep -fc 'hetero_phase.py' 2>/dev/null); d=${d:-0}
  o=$(pgrep -fc 'hetero_orch.py' 2>/dev/null); o=${o:-0}
  age=$(ps -eo etime,cmd | grep '[h]etero_orch.py' | head -1 | awk '{print $1}')
  item=$(ps -eo cmd | grep '[h]etero_phase.py --only' | head -1 | sed -n 's/.*--only \([A-Za-z0-9]*\).*/\1/p')
  echo "$(date -u +%H:%M:%S)Z queue=$q driver=$d leg=$o item=${item:-none} leg_age=${age:-none}"
  if [ "$q" = "0" ] && [ "$d" = "0" ] && ! pgrep -f '[l]aunch07' > /dev/null; then
    echo "$(date -u +%H:%M:%S)Z NOTHING RUNNING -- launcher and queue both gone"
  fi
  sleep 60
done
