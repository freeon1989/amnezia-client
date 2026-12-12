#!/usr/bin/env python3

import argparse
import hashlib
import ipaddress
import json
import sys
import urllib.error
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

RIPE_URLS = (
    "https://ftp.ripe.net/ripe/stats/delegated-ripencc-extended-latest",
    "https://ftp.ripe.net/pub/stats/ripencc/delegated-ripencc-extended-latest",
)
IPDENY_URL = "https://www.ipdeny.com/ipblocks/data/aggregated/ru-aggregated.zone"
MIN_CIDRS = 4000
MIN_IPS = 20_000_000
CROSS_CHECK_MIN_RATIO = 0.8
USER_AGENT = "FreeonVPN-ru-subnets"

BLOCKED_NETWORKS = (
    ipaddress.IPv4Network("0.0.0.0/8"),
    ipaddress.IPv4Network("10.0.0.0/8"),
    ipaddress.IPv4Network("100.64.0.0/10"),
    ipaddress.IPv4Network("127.0.0.0/8"),
    ipaddress.IPv4Network("169.254.0.0/16"),
    ipaddress.IPv4Network("172.16.0.0/12"),
    ipaddress.IPv4Network("192.0.0.0/24"),
    ipaddress.IPv4Network("192.0.2.0/24"),
    ipaddress.IPv4Network("192.168.0.0/16"),
    ipaddress.IPv4Network("198.18.0.0/15"),
    ipaddress.IPv4Network("198.51.100.0/24"),
    ipaddress.IPv4Network("203.0.113.0/24"),
    ipaddress.IPv4Network("224.0.0.0/4"),
    ipaddress.IPv4Network("240.0.0.0/4"),
)


class SubnetUpdateError(Exception):
    pass


def fetch_text(url, timeout=120):
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        charset = response.headers.get_content_charset() or "utf-8"
        return response.read().decode(charset, errors="replace")


def fetch_first(urls):
    errors = []
    for url in urls:
        try:
            return fetch_text(url)
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            errors.append(f"{url}: {exc}")
    if errors:
        print("warning: " + "; ".join(errors), file=sys.stderr)
    return None


def range_to_cidrs(start, count):
    networks = []
    if count <= 0 or start < 0 or start > 0xFFFFFFFF:
        return networks
    end = min(start + count, 0x100000000)
    while start < end:
        remaining = end - start
        alignment = 0x100000000 if start == 0 else (start & -start)
        size = 1 << (remaining.bit_length() - 1)
        while size > remaining or size > alignment:
            size >>= 1
        if size <= 0:
            break
        prefix = 32 - (size.bit_length() - 1)
        networks.append(ipaddress.IPv4Network((start, prefix)))
        start += size
    return networks


def usable(network):
    if network.version != 4 or network.prefixlen < 1 or network.prefixlen > 32:
        return False
    return not any(network.overlaps(blocked) for blocked in BLOCKED_NETWORKS)


def parse_ripe(text):
    networks = []
    if not text:
        return networks
    for line in text.splitlines():
        if not line or line.startswith("#") or line.startswith("2|"):
            continue
        parts = line.split("|")
        if len(parts) < 7:
            continue
        _registry, country, family, start, value, _date, status = parts[:7]
        if country != "RU" or family != "ipv4":
            continue
        if status not in ("allocated", "assigned"):
            continue
        try:
            count = int(value)
            address = int(ipaddress.IPv4Address(start))
        except (ValueError, ipaddress.AddressValueError):
            continue
        networks.extend(range_to_cidrs(address, count))
    return networks


def parse_ipdeny(text):
    networks = []
    if not text:
        return networks
    for line in text.splitlines():
        entry = line.strip()
        if not entry or entry.startswith("#") or entry.startswith(";"):
            continue
        try:
            networks.append(ipaddress.IPv4Network(entry, strict=False))
        except (ValueError, ipaddress.AddressValueError, ipaddress.NetmaskValueError):
            continue
    return networks


def normalize(networks):
    usable_networks = [network for network in networks if usable(network)]
    collapsed = list(ipaddress.collapse_addresses(usable_networks))
    return sorted(collapsed, key=lambda network: (int(network.network_address), network.prefixlen))


def ip_count(networks):
    return sum(network.num_addresses for network in networks)


def passes_sanity(networks):
    return len(networks) >= MIN_CIDRS or ip_count(networks) >= MIN_IPS


def publishable(networks):
    return len(networks) >= MIN_CIDRS and ip_count(networks) >= MIN_IPS


def intervals(networks):
    spans = sorted((int(network.network_address), int(network.broadcast_address)) for network in networks)
    merged = []
    for start, end in spans:
        if not merged or start > merged[-1][1] + 1:
            merged.append([start, end])
        else:
            merged[-1][1] = max(merged[-1][1], end)
    return merged


def overlap_ips(left, right):
    left_spans = intervals(left)
    right_spans = intervals(right)
    left_index = 0
    right_index = 0
    total = 0
    while left_index < len(left_spans) and right_index < len(right_spans):
        start = max(left_spans[left_index][0], right_spans[right_index][0])
        end = min(left_spans[left_index][1], right_spans[right_index][1])
        if start <= end:
            total += end - start + 1
        if left_spans[left_index][1] < right_spans[right_index][1]:
            left_index += 1
        else:
            right_index += 1
    return total


def overlap_ratio(left, right):
    smaller = min(ip_count(left), ip_count(right))
    if smaller <= 0:
        return 0.0
    return overlap_ips(left, right) / smaller


def canonical_text(cidrs):
    return "".join(f"{cidr}\n" for cidr in cidrs)


def sha256_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def build_payload(cidrs, source, addresses, updated_at=None):
    stamp = updated_at or datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    body = canonical_text(cidrs)
    return {
        "updated_at": stamp,
        "source": source,
        "cidr_count": len(cidrs),
        "ip_count": addresses,
        "sha256": sha256_text(body),
        "cidrs": list(cidrs),
    }


def choose_lists(ripe_text, ipdeny_text):
    ripe = normalize(parse_ripe(ripe_text)) if ripe_text else []
    ipdeny = normalize(parse_ipdeny(ipdeny_text)) if ipdeny_text else []
    ripe_ok = publishable(ripe)
    ipdeny_ok = publishable(ipdeny)
    if ripe_ok and ipdeny_ok:
        ratio = overlap_ratio(ripe, ipdeny)
        if ratio < CROSS_CHECK_MIN_RATIO:
            raise SubnetUpdateError(f"cross-check failed: overlap {ratio:.3f}")
        return [str(network) for network in ripe], "ripe", ip_count(ripe)
    if ripe_ok:
        return [str(network) for network in ripe], "ripe", ip_count(ripe)
    if ipdeny_ok:
        return [str(network) for network in ipdeny], "ipdeny", ip_count(ipdeny)
    ripe_sanity = passes_sanity(ripe)
    ipdeny_sanity = passes_sanity(ipdeny)
    if ripe_sanity or ipdeny_sanity:
        raise SubnetUpdateError(
            f"refusing to publish ripe={len(ripe)} cidrs/{ip_count(ripe)} ips, "
            f"ipdeny={len(ipdeny)} cidrs/{ip_count(ipdeny)} ips"
        )
    raise SubnetUpdateError("no source passed the sanity check")


def write_output(directory, cidrs, payload):
    path = Path(directory)
    path.mkdir(parents=True, exist_ok=True)
    text = canonical_text(cidrs)
    (path / "ru-subnets.txt").write_text(text, encoding="utf-8", newline="\n")
    encoded = json.dumps(payload, indent=2, ensure_ascii=True) + "\n"
    (path / "ru-subnets.json").write_text(encoded, encoding="utf-8", newline="\n")


def main(argv=None):
    parser = argparse.ArgumentParser(description="Build the free RU IPv4 subnet list.")
    parser.add_argument("--output-dir", required=True)
    args = parser.parse_args(argv)

    ripe_text = fetch_first(RIPE_URLS)
    try:
        ipdeny_text = fetch_text(IPDENY_URL)
    except (urllib.error.URLError, TimeoutError, OSError) as exc:
        print(f"warning: {IPDENY_URL}: {exc}", file=sys.stderr)
        ipdeny_text = None

    try:
        cidrs, source, addresses = choose_lists(ripe_text, ipdeny_text)
    except SubnetUpdateError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    payload = build_payload(cidrs, source, addresses)
    write_output(args.output_dir, cidrs, payload)
    print(
        f"source={source} cidrs={payload['cidr_count']} ips={payload['ip_count']} sha256={payload['sha256']}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
