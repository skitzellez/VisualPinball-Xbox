# license:GPLv3+
# Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox
# Writes the data files of a package without their spaces and line breaks. python pack_json.py <folder>
import json
import os
import sys

before = after = 0
for base, _, files in os.walk(sys.argv[1]):
    for name in files:
        if name.lower().endswith(".json"):
            path = os.path.join(base, name)
            raw = open(path, "rb").read()
            try:
                data = json.loads(raw)
            except ValueError:
                continue
            new = json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
            assert json.loads(new) == data
            before += len(raw)
            after += len(new)
            open(path, "wb").write(new)
print(f"data files {before // 1000000} MB -> {after // 1000000} MB")
