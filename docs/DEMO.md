# Ten-minute demonstration

Before presenting, start Docker Desktop on a Mac, run `./run.sh --test` once to cache dependencies, and enlarge the terminal to at least 78 × 24. Keep the [test report](../reports/tests.csv) open. Use two terminals in the project directory and run only one live drive at a time.

|Time|Presenter|Action and talking points|
|---|---|---|
|0:00–0:45|A|Show the process diagram. Identify the parent, sensor pipe and loopback UDP peer. Explain logical seconds.|
|0:45–2:15|A|Run the standard dashboard. Point out demand at 10, rejected frames at 15–17, braking at 20, closure at 25, remote cap at 35, fan at 45 and shutdown at 55. Press d near 60. Show recovery and the actual end cell.|
|2:15–3:15|A|Show GPS, the low battery run and route completion. Explain two consumed intervals by t=3 and why completion takes longer.|
|3:15–5:00|B|Start --demo at 0 seconds. Use n to see accepted, duplicate, unverified, irrelevant and expired verdicts. Point to the changed route. Resume, use + twice, and show camera recovery.|
|5:00–6:00|B|Run dual loss and disagreement. Explain controlled stopping and nearest-range fallback.|
|6:00–7:00|A|Run combined conditions. Trace thermal, collision, remote and charge priority.|
|7:00–8:10|B|Record a fresh standard drive. Replay its thermal incident and export the stored explanation.|
|8:10–9:20|B|Run SIL and show the CSV. Explain an independently derived threshold and a negative test.|
|9:20–10:00|Both|Summarize evidence and limits. Invite a changed input and predict its effect before running.|

## Commands in order

```bash
./run.sh --standard --dashboard
tail -4 logs/gps.csv
./run.sh --battery 21 --fast | grep -E 'low battery|  5s'
./run.sh --complete-route --fast | tail -3
./run.sh --demo
./run.sh --scenario scenarios/sensor_failure.csv --fast
./run.sh --scenario scenarios/disagreement.csv --fast
./run.sh --scenario scenarios/combined.csv --fast
./run.sh --standard --fast
./run.sh --list-incidents
./run.sh --replay latest
summary=$(./run.sh --export latest)
cat "$summary"
./run.sh --test | tail -6
head reports/tests.csv
```

## Advanced dashboard rehearsal

Press **r** to restart from zero, paused, with the original scenario and battery settings. Press **n** to move one second or **e** to reach the next event. Watch the time counter because several events can share one tick. The last V2V message is timestamped. The warnings line shows what applies now.

|Pause at|What to point out|What to explain|
|---|---|---|
|0 s|Demand 40, speed 0, 14 steps|The PID initially requests maximum duty. The motor needs time to accelerate.|
|1 s|P on the top row, stars moving down the left|A valid pothole report makes the original path more expensive. The replacement is equally short.|
|2–5 s|DUPLICATE, UNVERIFIED, IRRELEVANT, EXPIRED|Each report fails a different check. Having the key alone cannot prove a hazard exists.|
|8 s|W at (2,0), route grows to 15 steps|The temporary closure forces backtracking.|
|9–16 s|Camera health, C1002 and target 30|The controller limits speed until it receives three good samples.|
|17 s|Six rejected frames, one flood|Three excess speed frames plus unknown ID, wrong length and checksum account for all six.|
|20 s|Press d. Read 18.20 m, 1.82 s and 0% PWM.|Braking comes from local perception. Regeneration credits actual speed loss. Step until speed reaches zero and watch recovery stop.|
|25–30 s|A* closure, then restored music|The route starts at the current cell. Clearing the obstacle restores propulsion.|
|35–40 s|Press d again. Watch the remote countdown.|The plain BRAKE warning limits speed for five seconds. Its historical verdict remains after the limit expires.|
|45–50 s|Fan on at 95 C, off at 78 C|Separate switching thresholds prevent chatter.|
|55–65 s|Pack temperature, P0A7E and denied clear|The controller requires both safe temperature and a clear request.|
|70 s|Position (3,1), charge 52.4575%|The timed run ends before arrival. Press q to close and inspect the recorded drive.|

## Backup

If curses is unavailable use `./run.sh --advanced --fast` and inspect logs/output.log. If Docker is unavailable use the prepared logs, reports/tests.csv and incident CSV files as previously recorded evidence. Identify these as saved results. For a surprise test copy a scenario, change a single value and adjust its expectation independently. Keep the supplied baseline intact.
