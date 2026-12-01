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
  # --- server watchdog (integrated 2026-12-01): restart a DEAD server when no leg is in flight.
  # After the engine is OOM-killed the wrapper LINGERS with the port answering, so the health
  # signal is the MODEL ID in /models, NOT the port. Restart only when leg=0: a leg in flight
  # is using the server, and a dead server's leg has already died, so waiting for leg=0 is safe.
  # Cooldown (600 s/server) stops a restart-loop if it keeps dying -- the KV cap is the real fix.
  LB=/home/william-ament/Documents/strata/Strata/launch-both.sh
  now=$(date +%s)
  if ! curl -fsS -m 8 http://localhost:8787/models 2>/dev/null | grep -q 'qwen3.8-flash-next-coder'; then
    if [ "$o" = "0" ] && [ $((now - ${CODER_RESTART:-0})) -ge 600 ]; then
      echo "$(date -u +%H:%M:%S)Z CODER :8787 DEAD (no model in /models) -- restarting, no leg in flight"
      CODER_RESTART=$now
      ( pkill -f 'server.py.*--port 8787' 2>/dev/null; sleep 5; "$LB" --coder-only >/dev/null 2>&1 ) &
    elif [ "$o" != "0" ]; then
      echo "$(date -u +%H:%M:%S)Z CODER :8787 DEAD but leg=$o in flight -- not restarting (would kill it)"
    fi
  fi
  if ! curl -fsS -m 8 http://localhost:8080/models 2>/dev/null | grep -q 'swift-1.5-iq3_s'; then
    if [ "$o" = "0" ] && [ $((now - ${PLANNER_RESTART:-0})) -ge 600 ]; then
      echo "$(date -u +%H:%M:%S)Z PLANNER :8080 DEAD (no model in /models) -- restarting, no leg in flight"
      PLANNER_RESTART=$now
      ( pkill -f 'server.py.*--port 8080' 2>/dev/null; sleep 5; "$LB" --planner-only >/dev/null 2>&1 ) &
    elif [ "$o" != "0" ]; then
      echo "$(date -u +%H:%M:%S)Z PLANNER :8080 DEAD but leg=$o in flight -- not restarting (would kill it)"
    fi
  fi
  sleep 60
done
