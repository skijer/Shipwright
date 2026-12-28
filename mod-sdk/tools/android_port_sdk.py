"""Resolve a maintainer-pinned Android SDK for one exact upstream revision."""
import json
import os
import re
import sys


def resolve(config, upstream):
    values = json.loads(config)
    if not isinstance(values, dict) or values.get("upstream") != upstream or not re.fullmatch("[0-9a-f]{40}", upstream):
        raise ValueError("Android SDK configuration must match the requested upstream commit")
    for key, pattern in (("commit", "[0-9a-f]{40}"), ("run", "[1-9][0-9]*"), ("sha256", "[0-9a-f]{64}")):
        if not isinstance(values.get(key), str) or not re.fullmatch(pattern, values[key]):
            raise ValueError(f"Invalid Android SDK configuration field: {key}")
    return {key: values[key] for key in ("commit", "run", "sha256")}


if __name__ == "__main__":
    try:
        for name, value in resolve(os.environ["PORT_SDK"], sys.argv[1]).items():
            print(f"{name}={value}")
    except ValueError as exc:
        sys.exit(str(exc))
