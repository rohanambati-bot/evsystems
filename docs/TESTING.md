# Validation record

Run `./run.sh --test` from the root. On Linux use `make sanitize` for the same suite under AddressSanitizer and UndefinedBehaviorSanitizer. The [CSV report](../reports/tests.csv) lists expected and observed values. A mismatch identifies the scenario, tick and field or named invariant. A failed comparison returns a nonzero suite status. A deliberate wrong expectation checks that failure path.

## Method and results

On Debian ARM64 with GCC 12.2.0 the release and instrumented suites each passed 163 checks with zero failures. No sanitizer diagnostics appeared. Linux ASan's default leak checking covers normal parent exits. Forked workers use _exit and do not run exit-time leak checks. No separate Valgrind run was performed.

tests/unit.c calls controller, diagnostic and fusion routines directly. tests/test.sh runs the actual three-process executable in a temporary directory, reads independent trace columns and checks outputs. Expectations come from threshold definitions, arithmetic and hand-traced grid movement. The deterministic comparison uses the first execution only to check repeatability.

|Case|Expected|Observed|
|---|---|---|
|Standard fusion and TTC|18.20 m and 1.82 s|18.20 and 1.82|
|Telemetry PWM bounds|71 samples in range|71|
|Five-second GPS|15 correct samples|15|
|Charge from 21 after two intervals|19.8889%|19.8889%|
|First five same-ID frames then sixth|0 then 1 flood|0 then 1|
|Rejected standard frames|2 + 3 + 1|6|
|Shutdown|two children, none left|2 then 0|
|End and extended positions|(2,0) and (7,7)|(2,0) and (7,7)|

## Scenario coverage

- standard and advanced exercise all scheduled missions and cooperative events.
- charge_boundary, low_battery, depletion, overheating and combined exercise caps, zero charge, latching and priority conflicts.
- camera_failure, lidar_failure, disagreement, sensor_failure and sensor_jump cover availability, uncertainty, recovery and rate checks.
- pothole, water, obstruction and unreachable exercise route selection and map changes.
- expired, duplicate, unauthenticated and verification cover time, authenticity, consistency, sequence and relevance.
- boundaries covers five/six frames, TTC 2.00/1.99, negative closing, 90/85/80°C hysteresis and invalid readings. Unit checks include 20/19.999% charge, 80/80.01 km/h, bad variance, regeneration saturation and duplicate DTCs. Overheating checks 60/61°C.

Malformed rows and flags are expected to return 2. The suite also checks replay, export, rotation, repeatability and standard UDP rejection. An earlier manual real-time run took 70.218 seconds and matched fast output and telemetry byte for byte. A pseudo-terminal exercise covered pause, stepping, diagnostics, rate controls, resume and quit. The revised dashboard also passed a separate Docker pseudo-terminal exercise. It started paused at zero, showed help, stepped from tick 5 to event 7, held at 7 while resized to 60 × 15, recovered at 100 × 32 and reached tick 70. These interactive observations are separate from the 163 checks. Tests do not establish worst-case scheduling latency or real-world vehicle safety.
