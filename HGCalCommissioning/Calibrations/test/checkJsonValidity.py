import json
import glob
import sys

base_dir: str = sys.argv[1] if len(sys.argv) > 1 else "./"
errors_found: bool = False

# try to decode all json found recursively
for url in glob.glob(f"{base_dir}/**/*.json", recursive=True):
    try:
        with open(url, "r") as stream:
            json.load(stream)
    except Exception as e:
        print(f"{url} has syntax errors {e}")
        errors_found = True

# bomb if errors found
if errors_found:
    raise ValueError("Syntax errors have been found!")
else:
    print("All json have correct syntax!")
