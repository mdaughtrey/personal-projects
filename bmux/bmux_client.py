#!/usr/bin/env python3
"""Command-line client for the bmux HTTP API."""

import argparse
import json
import sys
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", default="http://bmux:8765",
                        help="Server URL (default: http://bmux:8765)")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("health")
    sub.add_parser("sources")
    select = sub.add_parser("select")
    select.add_argument("slot", type=int)
    for action in ("play", "pause", "next", "previous", "up", "down"):
        sub.add_parser(action)
    args = parser.parse_args()
    if args.command in ("health", "sources"):
        path, method = args.command, "GET"
    elif args.command == "select":
        path, method = f"sources/{args.slot}/select", "POST"
    elif args.command in ("up", "down"):
        path, method = f"volume/{args.command}", "POST"
    else:
        path, method = f"transport/{args.command}", "POST"
    request = Request(f"{args.url.rstrip('/')}/api/v1/{path}", method=method)
    try:
        with urlopen(request, timeout=10) as response:
            print(json.dumps(json.load(response), indent=2))
    except HTTPError as exc:
        print(f"Server returned HTTP {exc.code}: {exc.read().decode('utf-8', 'replace')}",
              file=sys.stderr)
        return 1
    except (URLError, OSError, json.JSONDecodeError) as exc:
        print(f"Request failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
