"""Pack fresh C simulator traces into an offline browser dashboard."""
import base64
import csv
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
web = root / "web"


def read_csv(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def simulate(folder):
    # The mounted workspace is read-only. Only the temporary folder receives logs.
    script = """
    cd /tmp
    mkdir logs incidents
    ln -s /project/scenarios .
    gcc -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Werror -O2 \
        -I/project/include /project/src/*.c -o nexus -lcrypto -lncurses -lm
    for file in scenarios/*.csv; do
        name=$(basename "$file" .csv)
        mode=--advanced
        if [ "$name" = standard ]; then mode=--standard; fi
        SMARTEV_WEB=1 ./nexus "$mode" --fast --scenario "$file" >run.log || {
            cat run.log >&2
            exit 1
        }
        mkdir "/out/$name"
        cp logs/telemetry.csv logs/web.csv "/out/$name/"
    done
    """
    if not shutil.which("docker"):
        raise SystemExit("Install Docker Desktop to rebuild the dashboard.")
    if subprocess.run(["docker", "info"], capture_output=True).returncode:
        subprocess.run(["docker", "desktop", "start"], check=True)
    subprocess.run(["docker", "build", "-q", "--target", "tools", "-t", "smartev-tools", str(root)], check=True)
    subprocess.run(["docker", "run", "--rm", "--network", "none", "--user",
                    f"{os.getuid()}:{os.getgid()}", "-v", f"{root}:/project:ro",
                    "-v", f"{folder}:/out", "smartev-tools", "bash", "-ec", script], check=True)


with tempfile.TemporaryDirectory(dir=root / "build") as tmp:
    folder = Path(tmp)
    simulate(folder)
    drives = {}
    for path in sorted(folder.iterdir()):
        trace = read_csv(path / "telemetry.csv")
        extra = read_csv(path / "web.csv")
        if len(trace) != 71 or len(trace) != len(extra):
            raise ValueError(f"Incomplete drive: {path.name}")
        for tick, (row, detail) in enumerate(zip(trace, extra)):
            if row["time"] != detail["time"] or tick != int(row["time"]):
                raise ValueError(f"Misaligned trace: {path.name}")
            row.update(detail)
        drives[path.name] = trace

page = (web / "index.html").read_text()
page = page.replace("/*STYLES*/", (web / "dashboard.css").read_text())
page = page.replace("/*SCRIPT*/", (web / "dashboard.js").read_text())
page = page.replace("__TRACES__", json.dumps(drives, separators=(",", ":")).replace("<", r"\u003c"))
page = page.replace("__CAR__", base64.b64encode((web / "vehicle.png").read_bytes()).decode())
output = root / "build" / "SmartEV.html"
output.write_text(page)
print(f"Built {output} with {len(drives)} simulator runs")
