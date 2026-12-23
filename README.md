# SmartEV Nexus

A three-process C17 electric vehicle simulator for the PES University × Wipro capstone. Follow a 70-second drive, inspect decisions, replay incidents and run scripted software-in-the-loop tests. All communication stays inside the Linux host or container. This teaching model makes no automotive certification claim.

## Start a guided drive

On a Mac with Docker Desktop, double-click **SmartEV Demo.command** or run `./run.sh --demo` from the project folder. The advanced dashboard starts paused at 0 seconds. For the original assignment use `./run.sh --standard --paused`.

|Key|Action|
|---|---|
|n|Advance exactly one second and pause|
|e|Run all intervening ticks and pause at the next logged event|
|r|Restart the same scenario at 0 seconds, paused. Saved incidents remain available.|
|Space|Resume or pause continuous playback|
|d|Toggle network counters and diagnostics, including energy recovery|
|+ / -|Increase or decrease playback rate|
|?|Open or close the on-screen guide. Time freezes while it is open.|
|q|Close the dashboard and print the final readings|

Use at least 78 columns by 24 rows. A smaller window holds the current frame until you resize. At the end of a demo or stepped drive press r to restart or n or q to finish. Restart rotates output.log and replaces the live GPS and telemetry files. Redirection or a dumb terminal selects text output and disables interactive pause.

## Build and validate

On Debian or Ubuntu install the build dependencies, then work from the project root.

```bash
sudo apt-get update
sudo apt-get install build-essential libssl-dev libncurses-dev bash
make
./run.sh --standard --fast
./run.sh --advanced --dashboard
./run.sh --test
```

On Apple Silicon install and start Docker Desktop. Run the same three script commands directly in Terminal. The script builds the tools stage, mounts this directory at /app and runs ARM64 Linux. The first build requires network access for Debian packages. For an isolated image and for development targets use these commands.

```bash
docker build --platform linux/arm64 -t smartev .
docker run --rm -it smartev --advanced --dashboard
docker run --rm -v "$PWD:/app" --entrypoint make smartev sanitize
```

Mount the project when you want logs to survive container removal. On Linux, make run, make debug, make test, make sanitize and make clean respectively launch, build build/debug, validate, run instrumented validation and remove build products.

## Drives and recordings

```bash
./run.sh
./run.sh --standard
./run.sh --battery 21 --fast
./run.sh --complete-route --fast
./run.sh --scenario scenarios/sensor_failure.csv --fast
./run.sh --advanced --fast
./run.sh --list-incidents
./run.sh --replay latest
./run.sh --export latest
./run.sh --help
```

Default playback takes about 70 seconds. Custom scenarios enable advanced logic unless explicitly run with --standard. Battery overrides accept whole percentages 0–100. Existing expectations remain in force when overriding inputs. Use one drive at a time per directory. Each run rotates logs/output.log to logs/output.previous.log and replaces logs/gps.csv and logs/telemetry.csv. The test harness runs in a temporary directory. Incident IDs are filenames and exports appear under reports/.

The latest shortcut refers to the most recently triggered recording made by this version. For older recordings pass an ID from `--list-incidents`. If a drive produces no incident, latest continues to point to the preceding recording.

## Troubleshooting

- If Docker cannot mount the project, check Docker Desktop file sharing and run from the project directory. After changing platforms run make clean inside Linux.
- For missing headers install the development packages above. If the terminal is blank check TERM and window size.
- Exit 2 indicates invalid arguments or input. Exit 1 can indicate an assertion mismatch, unavailable route in completion mode, or runtime error. Inspect the first failing CSV row and decision timeline. A stopped car can have an open route.
- The brief names three bonus categories without defining them. The report maps the specified missions and enhancements individually.

See [architecture](docs/ARCHITECTURE.md), [equations and CSV format](docs/ENGINEERING.md), [testing](docs/TESTING.md), [report](reports/PROJECT_REPORT.md), [demo](docs/DEMO.md) and [viva](docs/VIVA.md).

## Browser dashboard

On a Mac, double-click **SmartEV Web.command** or run `./run.sh --web` with Python 3 and Docker Desktop installed. The launcher compiles the C simulator, runs the included scenarios in an isolated container, and opens **build/SmartEV.html**. You can copy that single HTML file to another computer for offline playback. Rebuild it after changing the simulator or scenario CSVs.

The page starts paused on Advanced drive. Use the selector to change scenarios, drag the timeline to rewind, or click an event to inspect its tick. Space, N, E, R, D, +, − and ? control playback. Diagnostics shows the speed chart and fault codes. Event log exports the selected run through the current tick as CSV. The browser plays captured simulator data independently of any running terminal session. The vehicle image is illustrative.
