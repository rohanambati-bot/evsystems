# Engineering notes

## Longitudinal model

Tick zero is an initial sample. Each later step represents one second. For error e = target − speed, trial integral I = clamp(previous I + e, −40, 40). PWM = clamp(target/1.6 + 2e + 0.15I + 0.3(e − previous e), 0, 100). Commit I only for unsaturated output. Zero demand resets controller memory. The feedforward term maps an ideal equilibrium of 160 km/h at full duty. Add clamp(0.18 × (1.6 PWM − speed), −12, 9) km/h per normal step. Emergency braking removes up to 22 km/h. Dual sensor loss removes up to 12. Thermal cutout, depletion and driver stop use idealized immediate stops.

Each interval starting with positive speed consumes 100 × 10 × 100 / (50 × 3600) = 5/9 percentage points. The assignment compresses ten electrical seconds into one moving simulation step. A stationary start first incurs consumption at t=2. Emergency recovery adds 0.02 × actual speed lost once per update, with charge bounded to [0,100]. The model omits voltage, efficiency and grade.

## Perception and diagnostics

Inverse variance weights 25 and 6.25 normalize to 0.8 and 0.2. At 18 and 19 metres this gives 18.2 m. Positive closing speed of 10 m/s yields TTC 1.82 s. Brake strictly below 2 s. A value of −1 indicates unavailable fusion or TTC. Nonpositive distances or variances invalidate fusion.

Advanced monitoring treats readings outside (0,250] m as failed. Missing samples are unavailable immediately, stale after two and failed after four. Explicit stale input starts at STALE. A change over 110 m per sample degrades confidence. After a fault, three good samples by default restore HEALTHY. During recovery valid samples can inform conservative braking. Disagreement over 5 m selects the nearer reading and raises uncertainty without assigning blame. One available sensor supplies range alone. No range requests a controlled stop. C1001 and C1002 are local simulation codes.

Coolant at 90°C switches the fan on and 80°C switches it off. Above 60°C pack temperature latches P0A7E until a clear at or below 60°C. The OBD snapshot precedes clearing and dynamics. 0x5B carries the assignment's charge percentage.

Warning bits in decimal are 1 overspeed (>80), 2 low charge, 4 dangerous obstacle, 8 thermal latch, 16 remote braking, 32 uncertain sensing, 64 temporary hazard and 128 empty charge.

## Navigation

Index = 8 × row + column, zero based. A* scans the open set for minimum g + Manhattan distance, resolving ties by lower index. Positive entry costs keep Manhattan admissible. Predecessors reconstruct the route. Every five positive-speed samples with a route advance one cell. Pauses preserve partial progress. Permanent closures and temporary costs are separate. With no route GPS holds position even if the independent motor model is running. Completion mode retains all 70 seconds, then extends to arrival, an unrecoverable stop or the 1000-tick guard. GPS uses (12.9340 + row × 0.0005, 77.5340 + column × 0.0005).

## Local protocols

CAN-style records use big-endian ID, length, eight padded bytes and XOR over ID bytes, length and used bytes. Check the allowlist and length before indexing. IDs are 0x100 speed, 0x110 coolant, 0x120 pack, 0x130 ranges, 0x160 closure and 0x170 diagnostic command. Temperatures use a +40 offset. Range fields are signed 16-bit tenths. −30001 and −30002 encode missing and stale samples. Count recognized IDs per tick, reject after five and count one flood per offending ID. XOR detects some accidental changes and provides no authentication. The eight requests at t=16 repeat 90 because individual fixture values were unspecified.

Plain BRAKE consists of five bytes and caps demand at 20 for [t,t+5). Other standard datagrams are rejected. Extended packets carry eight big-endian 32-bit fields (event, sender, type, cell, severity, timestamp, expiry, sequence) followed by 32 HMAC-SHA256 bytes. OpenSSL RAND_bytes generates a fresh in-memory key before fork. Compare with CRYPTO_memcmp. Only sender 1 is authorized. Check bounds and time, reject future reports, expire at the end tick or age over five seconds, then check seen IDs and increasing sequences. Fresh authorized reports consume their ID and sequence even if irrelevant. Only route cells qualify. An immediate obstruction requires reliable range at most 50 m. Other reports lack direct local corroboration. Authentication alone cannot prove road conditions.

Severity three water or obstruction blocks a cell. Other reports add four times severity to entry cost. Expiry removes the temporary overlay and reruns A*. A cell holds one report. Local collision checks run independently.

## Scenario format

Use the literal header `time,event,args`, unquoted comma-separated rows and integer ticks 0–70. Values persist until changed. See scenarios/advanced.csv for a combined example.

|Event|Arguments|
|---|---|
|speed|0–160 km/h|
|charge, recovery|initial percent or healthy sample count 1–30 respectively, at t=0|
|coolant, temp|coolant or pack °C from −40 to 200|
|range|LiDAR dm, camera dm, closing dm/s|
|loss|0 LiDAR or 1 camera, then 0 restore / 1 missing / 2 stale|
|block|row,column from 0 to 7|
|udp|1 BRAKE or 0 other|
|hazard|event ID,sender,type (1 pothole / 2 water / 3 obstruction),row,column,severity 1–3,stamp,end,sequence,valid MAC flag|
|unknown, size, checksum, obd, clear|no arguments|
|burst|count 1–32,speed|
|expect|telemetry column name,exact formatted value such as 18.20 or BRAKE|

The dashboard and telemetry UDP field show the latest verdict. Active warnings indicate current conditions. The ring retains 16 previous rows. A trigger captures them plus the current row and up to five following rows. Nearby triggers extend the same file. The events column is bounded to 511 characters per tick. Full messages also go to output.log.

The battery update removes floating-point error within 1e-10 percentage points of an integer. In charge_boundary.csv the eighteenth moving interval takes 30% to exactly 20%. The speed cap begins on the next interval. A driver request of zero remains STOPPED even when a remote or battery speed cap is active. The warning flags remain visible. The diagnostic recovery reading is the actual percentage-point credit for that tick after applying the 100% ceiling.
