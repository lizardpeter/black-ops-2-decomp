import os
from test_script_functions import CASES as ALL
n = os.environ.get("NAMES", "").split()
CASES = [c for i, c in enumerate(ALL) if (c["name"] in n if n else i >= 0)]
for c in CASES:
    c["inputs"] = c["inputs"][:int(os.environ.get("MAXN", "400"))]
