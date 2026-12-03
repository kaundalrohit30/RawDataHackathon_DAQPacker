import json
import sys
import questionary
import re


def parseJson(url: str):
    """wrap parsing of jsons"""
    d = {}
    try:
        with open(url, "r") as stream:
            d = json.load(stream)
    except Exception as e:
        print(f"Failed to parse dict from {url}")
        print(e)
    return d


# loop over inputs
merge_d = {}
for url in sys.argv[1:]:
    d = parseJson(url)
    duplicates = [k for k in d if k in merge_d]
    for k in duplicates:
        if not questionary.confirm(
            f"Would you replace {k} with values read from {url}, default=True"
        ).ask():
            d.pop(k)
            continue
    print(f"Merging {url} with {len(d)} keys")
    merge_d.update(d)

# fix arrays in string to single line
output = json.dumps(merge_d, indent=2)
output = re.sub(r",\s+", ", ", output)

# write final merged json
out_url = "merged.json"
with open(out_url, "w") as stream:
    stream.write(output)
print(f"Merged json in {out_url}")
