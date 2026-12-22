# Viva preparation

## C and Linux

1. **Why C17?** It exposes data layout, memory ownership and system calls while keeping the controller independent of a managed runtime.
2. **Why fixed-width integers?** The wire format requires two identifier bytes and one length byte regardless of the native int size.
3. **Why serialize explicitly?** Compilers can insert structure padding and machines can use different byte orders.
4. **How are simultaneous warnings represented?** Each occupies a separate bit. OR combines flags and AND tests membership.
5. **Why a function pointer table?** receive_frame associates an allowed identifier with its length and handler in one entry. No unchecked payload selects a function address.
6. **Why a linked list?** The active fault count changes. A pointer to the current link supports insertion and removal even at the head.
7. **Who owns a fault node?** The controller allocates it on first activation, frees it on removal and releases remaining nodes on exit.
8. **What does fork copy?** The child receives a separate address space and descriptors referring to inherited kernel objects. Later Car changes are private.
9. **Why close unused pipe ends?** A retained writer can prevent a reader from seeing EOF after a producer exits.
10. **Can read return fewer bytes than requested?** Yes. transfer advances the buffer pointer until the record is complete or an error occurs.
11. **How does the controller avoid startup races?** It binds and connects sockets before forking. Workers wait for explicit ticks.
12. **Why use poll?** It bounds the wait for each response. A missing marker can trigger an IPC failure.
13. **What is a zombie?** A terminated child whose status is still pending. stop_workers calls waitpid to collect it.
14. **Why use _exit in workers?** It avoids running the parent's exit handlers and flushing inherited standard I/O buffers.
15. **What makes scheduling cooperative?** Each stage returns before the next begins. The parent advances logical time after the entire cycle.
16. **What changes in fast mode?** Wall-clock waiting disappears. Input order, integration step and tick numbers stay fixed.

## Vehicle control

17. **What is the difference between requested and effective speed?** The first is driver input. The second incorporates safety limits and is the PID reference.
18. **What does the proportional term do?** It produces a correction proportional to present speed error.
19. **Why integrate error?** Persistent small errors accumulate and correct steady bias.
20. **How is windup limited?** Clamp the trial integral to ±40 and commit it only when the command is unsaturated.
21. **What does derivative action measure?** The error change over one second. An abrupt demand change can cause a kick.
22. **Why add feedforward?** Target divided by 1.6 supplies the model's equilibrium duty before feedback corrections.
23. **Can speed jump to 90 at t=10?** Normal acceleration is capped at 9 km/h per tick.
24. **How much charge does one moving interval use?** 100 A for ten electrical seconds uses 1000 ampere-seconds out of 180000, or 0.55556 percentage points.
25. **Why is charge still 21 at t=1?** The preceding interval began at rest. Two charged intervals have elapsed by t=3.
26. **How is regeneration counted once?** Multiply the current emergency step's actual speed reduction by 0.02. At rest that difference is zero.
27. **Why weight LiDAR more?** Its specified variance is one quarter the camera variance, yielding four times the weight.
28. **What is TTC at 18.2 m and 10 m/s?** 1.82 seconds. The local controller brakes.
29. **What if closing speed is negative?** Distance is increasing in this model. TTC is unavailable and cannot trigger braking.
30. **Why avoid averaging disagreeing sensors?** A long reading could conceal a short one. The conservative policy uses the nearer plausible value without identifying a culprit.
31. **What is the difference between stale and failed?** Stale marks old or repeatedly missing input. Four missing samples or an out-of-range value indicate failure.
32. **Why delay full recovery?** Requiring consecutive good samples reduces rapid switching when a sensor intermittently recovers.
33. **Why use fan hysteresis?** Separate switch points prevent chatter near a single threshold.
34. **Why does cooling alone leave the pack stopped?** The thermal fault is latched. Clearing must be requested while safe.
35. **What does the diagnostic snapshot read?** Speed, coolant, assignment charge and the active linked fault list.

## Navigation, networking and validation

36. **Why Manhattan distance?** Four-direction movement requires at least the sum of row and column offsets. Every traversable edge costs at least one.
37. **How does A* recover the route?** It stores a predecessor on each cheaper discovery and reverses the chain from destination to current cell.
38. **Why can a shortest route initially go backward?** The closure cuts off the right corridor. Backtracking reaches the remaining corridor.
39. **How does hazard expiry preserve permanent closures?** Temporary costs and permanent blocked flags are separate arrays.
40. **What does the XOR cover?** Both identifier bytes, length and exactly the declared payload bytes.
41. **Why check the length first?** It prevents reading beyond the declared frame capacity and protects handlers that need fixed fields.
42. **Why UDP for BRAKE?** It preserves the assignment's message boundary. Loopback restricts transport to the local machine. UDP provides no delivery guarantee.
43. **What does HMAC establish?** Integrity and possession of a shared key. A keyed sender can still make an inaccurate report.
44. **How do event IDs and sequences differ?** A repeated ID identifies an already processed event. A non-increasing sequence identifies old or reordered sender traffic.
45. **Why validate time as well?** A correctly signed report can arrive after its useful lifetime.
46. **When is a report irrelevant?** Its cell is absent from the current planned path. It does not change route costs.
47. **Can an unverified report cancel emergency braking?** No. assess computes local collision risk before report evaluation and decide gives collision priority over remote guidance.
48. **How does a circular buffer bound memory?** Tick modulo 16 selects the next slot. On trigger, older rows are copied in chronological order before overwriting.
49. **How is replay different from rerunning?** Replay reads saved CSV rows and decision reasons. It never creates workers or recomputes a state.
50. **What does software-in-the-loop establish here?** It compares the compiled controller's actual outputs with scenario expectations in a simulated environment. Hardware timing and physical safety remain outside scope.
51. **How are failures visible?** A CHECK record and report row show expected and actual fields. The process and suite return nonzero on mismatch.
52. **How is presentation isolated?** dashboard.c reads the controller snapshot and changes pacing. logger.c persists five-second snapshots independently.

## Surprise round

|Change|Predict before running|
|---|---|
|Start at 20%|No low warning at t=0. The first consumed interval takes charge below 20%.|
|Use range,200,200,100|TTC is exactly 2.00. No emergency brake.|
|Use range,199,199,100|TTC is 1.99. BRAKE wins over a remote cap.|
|Set pack to 60 then 61|Only 61 sets P0A7E. Cooling to 60 permits clearing.|
|Set coolant to 85 after 95|Fan remains on until 80 or lower.|
|Change burst count from five to six|One rejected excess frame and one flood alert.|
|Block cell 7,7|No route. GPS stays at the last reachable position.|
|Set report expiry to its arrival tick with an earlier timestamp|EXPIRED. The route remains unchanged.|
