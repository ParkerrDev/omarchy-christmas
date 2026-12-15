import math
import subprocess
import time

for end in [512, 845]:
    origin = 875 if end == 512 else 512
    start = time.monotonic()
    for i in range(34):
        t = i / 33
        x = round(origin + (end - origin) * (0.5 - 0.5 * math.cos(t * math.pi)))
        y = round(240 - 110 * math.sin(math.pi * t))
        subprocess.run(
            [
                "hyprctl",
                "dispatch",
                f"hl.dsp.window.move({{x={x},y={y},relative=false}})",
            ],
            check=True,
        )
        time.sleep(max(0, start + (i + 1) / 30 - time.monotonic()))
    time.sleep(0.6)
