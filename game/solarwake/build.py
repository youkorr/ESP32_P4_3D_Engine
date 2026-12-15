"""Build the Solar Wake PAPP with the Launcher's SDK."""
from pathlib import Path
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "examples" / "papp"))
import papp_common

if __name__ == "__main__":
    print(papp_common.build("solarwake", str(here), ["main.c", "scene.c"]))
