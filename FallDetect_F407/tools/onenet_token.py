#!/usr/bin/env python3
"""Generate an OneNET MQTT access token.

Example:
    python tools/onenet_token.py --product-id 123456 \
        --device-name elder_belt_01 --device-key BASE64_KEY --days 3650
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
import time
from urllib.parse import quote


def percent_encode(value: str) -> str:
    return quote(value, safe="-_~.")


def make_token(
    product_id: str,
    device_name: str,
    device_key: str,
    expiry: int,
) -> str:
    version = "2018-10-31"
    resource = f"products/{product_id}/devices/{device_name}"
    method = "sha1"
    string_for_signature = f"{expiry}\n{method}\n{resource}\n{version}"
    key = base64.b64decode(device_key)
    digest = hmac.new(
        key,
        string_for_signature.encode("utf-8"),
        hashlib.sha1,
    ).digest()
    signature = base64.b64encode(digest).decode("ascii")
    return (
        f"version={version}"
        f"&res={percent_encode(resource)}"
        f"&et={expiry}"
        f"&method={method}"
        f"&sign={percent_encode(signature)}"
    )


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--product-id", required=True)
    parser.add_argument("--device-name", required=True)
    parser.add_argument("--device-key", required=True)
    parser.add_argument(
        "--days",
        type=int,
        default=3650,
        help="Token validity in days; default is 3650.",
    )
    args = parser.parse_args()

    expiry = int(time.time()) + args.days * 24 * 60 * 60
    token = make_token(
        args.product_id,
        args.device_name,
        args.device_key,
        expiry,
    )
    print("expiry_unix =", expiry)
    print("expiry_local =", time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(expiry)))
    print("\nPut this value into Services/Cloud/onenet_config.h:\n")
    print(f'#define ONENET_TOKEN "{token}"')


if __name__ == "__main__":
    main()
