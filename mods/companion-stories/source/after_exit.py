"""One-shot upgrade after the current Skyrim session ends. No profile or process control."""
import sys
import time
from datetime import datetime
from upgrade import offline, prepare, apply, VERSION

if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions required")
    changes = prepare()
    print(datetime.now(), "Waiting for Skyrim and CK to exit", flush=True)
    while True:
        try:
            offline()
        except RuntimeError:
            time.sleep(3)
        else:
            break
    print(datetime.now(), "Applying verified update", flush=True)
    apply(changes)
    print(datetime.now(), "Completed", VERSION, flush=True)
