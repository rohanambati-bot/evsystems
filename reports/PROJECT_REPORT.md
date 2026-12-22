# SmartEV Nexus
## PES University × Wipro automotive capstone

### Abstract

SmartEV Nexus models an electric vehicle and two local data sources under a deterministic controller. A 70-second assignment drive and configurable fault scenarios connect embedded C concepts to inspectable decisions. The principal extension evaluates authenticated road reports while keeping local collision detection independent.

### Problem and objectives

A driver may request highway speed while battery, road and perception conditions demand conflicting action. A useful lab must show which input prevailed, whether communication was trusted and what the vehicle actually did. The objectives are reproducible timing, explainable priority, bounded actuation and repeatable validation without external vehicle access.

### Implementation and traceability

The controller forks a sensor producer and a nearby vehicle. It schedules them in order, validates input, selects the state, advances dynamics and navigation, and records results. The [architecture](../docs/ARCHITECTURE.md) and [engineering notes](../docs/ENGINEERING.md) describe interfaces and calculations.

|Requirement|Implementation|Validation evidence|
|---|---|---|
|M1 startup and state priority|main.c drive, controller.c decide, logger.c display|standard and combined|
|M2 speed, PID, battery|control and drive|unit, charge_boundary, low_battery, depletion|
|M3 fusion, emergency and regeneration|assess, fuse, control|standard t=20/30, boundaries, unit|
|M4 A* and GPS|plan, navigate, display|GPS check, unreachable, completion|
|M5 plain BRAKE|send_reports, verify, decide|t=35/39/40, invalid UDP|
|M6 temperature and OBD|diagnostics, fault|overheating, boundaries, OBD and clear checks|
|M7 local CAN validation|sensor_tick, receive_frame|t=15–17, boundaries|
|A1 hazard sharing|evaluate, expire, plan|pothole, water, obstruction|
|A2 verification|key_init, sign_report, evaluate|verification, expired, duplicate, unauthenticated|
|A3 sensor health|monitor, assess, decide|single and dual failures, disagreement, sensor_jump|
|A4 incident history and replay|trigger, record_tick, replay|timeline and summary checks|
|A5 scenario SIL|load, compare, tests/test.sh|[163 checks](tests.csv), negative exit test|
|Linux IPC and lifecycle|start_workers, exchange, stop_workers|worker count and termination checks|
|Dashboard and logging|draw, wait_tick, display|terminal exercise, rotation and GPS|
|Build and packaging|Makefile, run.sh, Dockerfile|ARM64 release, debug, sanitizer and packaged run|

### Results and discussion

GCC 12.2.0 compiled C17 with Wall, Wextra, Wpedantic and Werror without warnings. Both normal and instrumented validation passed 163 of 163 checks. Twenty-one scenario files cover the original and extended cases. The standard controller accepted 86 of 92 frames and flagged one flood. At t=20 the 1.82-second TTC forced zero propulsion. At t=25 the closure changed the remaining route to 18 steps. At t=60 the controller refused to clear the hot pack. At t=70 charge was 52.3949% at (2,0). Completion required until t=126. The advanced run instead ended at (3,1) after earlier hazard-based replanning.

### Limitations and future scope

This model uses idealized actuation, compressed electrical time, scripted sensors, a fixed grid and one authorized sender. Key possession does not establish report truth. The seven missions and five enhancements are mapped above. The brief did not enumerate the three bonus categories, so separate bonus credit remains unverified. Future work could calibrate the motor model against independent reference data and test multiple independent simulated reporters.

### Conclusion

The drive makes each decision inspectable from input through recorded outcome. Its most important demonstration is that a valid local emergency can override network guidance, while misleading or stale reports leave the trusted route unchanged.
