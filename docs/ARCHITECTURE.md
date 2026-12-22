# Architecture

```text
                 validated scenario, inherited at fork
                    /             |               \
 sensor simulator <--- tick --- controller --- tick ---> nearby vehicle
    sensor_tick                 exchange                   send_reports
          |                         ^                           |
          +---- pipe records -------+------ 127.0.0.1 UDP ------+
                                    |
                      diagnostics, decisions, dynamics
                         navigation and recording
                                    |
                        terminal / CSV / replay
```

The parent owns all trusted vehicle data. Workers receive copies of configuration at fork. Only the controller writes files. The nearby worker sees the scenario independently of controller state. Two ephemeral connected loopback sockets avoid fixed-port conflicts.

## Cooperative schedule

1. main.c loads scenario.c rules and initializes the route. Each tick expires temporary hazards.
2. ipc.c requests sensor work. can.c emits configured events in file order and one persistent range sample, then the worker sends an all-zero terminator. The controller counts and validates before dispatch. adas.c assesses these readings.
3. Only then does the controller request UDP work. v2v.c verifies each datagram until the empty end marker. A three-second poll deadline per record exposes worker failure. Each pipe record is a single small write. A child failure can end the run with a controller incident.
4. Charge the previous moving interval. controller.c applies fan hysteresis, linked diagnostics, state selection and motor dynamics. navigation.c advances from the resulting speed.
5. blackbox.c compares expectations and records the tick. logger.c snapshots every fifth tick. dashboard.c handles wall-clock delays and input. No simulation time passes while paused.
6. On shutdown the parent closes tick writers, terminates and waits for both workers, frees faults and closes streams. Child exits use _exit to avoid flushing inherited streams.

## State selection

```text
from any state on each tick
  latched thermal fault?  yes --> STOPPED
           no
  imminent collision?     yes --> BRAKE
           no
  active BRAKE datagram?  yes --> SLOW
           no
  charge below 20%?       yes --> SLOW
           no
  positive request?       yes --> CRUISE
           no                 --> STOPPED
```

Zero usable charge inhibits propulsion. In advanced mode losing both sensors requests STOPPED with controlled deceleration. Remaining uncertainty caps demand at 30. Thermal shutdown and local collision decisions retain precedence. STOPPED describes the request during controlled deceleration. Warnings are independent flags. Every change of state or reason enters the timeline.

The shared header defines Car, Config, Sensor, Event, Report and Fault. Scenario capacity is 512 events. The map has 64 cells. Only active diagnostic nodes require application-managed dynamic storage during control. The CSV reader also releases its getline buffer.

## Playback and files

The controller takes an exclusive advisory lock on logs/.drive.lock before rotating output. An overlapping drive in the same directory exits with a diagnostic. GPS and telemetry use line buffering so a paused drive can be inspected immediately. The recorder publishes its incident ID through an atomic rename to incidents/.latest. Explicit IDs remain valid for pre-index recordings.

The e control bypasses the rendering delay until a tick contains a logged event. It performs all CAN checks, control calculations, navigation and recorder updates along the way. The guide and small-window state hold the current tick. A quit request leaves the final time at the last processed sample.
