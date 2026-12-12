import ipaddress
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import update_ru_subnets as updater


def gapped_ripe(count, first="51.0.0.0"):
    lines = ["2|ripencc|20261212|1|19800101|20261212|+0000"]
    start = int(ipaddress.IPv4Address(first))
    step = 8192 * 2
    for index in range(count):
        address = ipaddress.IPv4Address(start + index * step)
        lines.append(f"ripencc|RU|ipv4|{address}|8192|20200101|allocated|abc")
    lines.append("ripencc|RU|ipv4|10.0.0.0|256|20200101|allocated|priv")
    lines.append("ripencc|RU|ipv4|127.0.0.1|1|20200101|assigned|loop")
    lines.append("ripencc|RU|ipv4|224.0.0.0|256|20200101|allocated|multi")
    lines.append("ripencc|DE|ipv4|53.0.0.0|256|20200101|allocated|other")
    lines.append("ripencc|RU|ipv6|2001:db8::|32|20200101|allocated|v6")
    lines.append("ripencc|RU|ipv4|not-an-ip|256|20200101|allocated|bad")
    lines.append("ripencc|RU|ipv4|51.9.0.0|256|20200101|reserved|hold")
    return "\n".join(lines) + "\n"


def gapped_zone(count, first="51.0.0.0"):
    lines = ["# aggregated"]
    start = int(ipaddress.IPv4Address(first))
    step = 8192 * 2
    for index in range(count):
        network = ipaddress.IPv4Network((start + index * step, 19))
        lines.append(str(network))
    lines.append("10.0.0.0/8")
    lines.append("not-a-cidr")
    return "\n".join(lines) + "\n"


class UpdateRuSubnetsTest(unittest.TestCase):
    def test_range_splits_unaligned_blocks(self):
        networks = updater.range_to_cidrs(int(ipaddress.IPv4Address("51.1.0.0")), 384)
        self.assertEqual([str(network) for network in networks], ["51.1.0.0/24", "51.1.1.0/25"])

    def test_adjacent_prefixes_collapse_and_specials_are_dropped(self):
        parsed = updater.parse_ipdeny("51.1.0.0/25\n51.1.0.128/25\n10.1.0.0/16\n127.0.0.0/8\n224.0.0.0/4\n")
        normalized = updater.normalize(parsed)
        self.assertEqual([str(network) for network in normalized], ["51.1.0.0/24"])

    def test_ripe_keeps_allocated_russian_ipv4_only(self):
        networks = updater.normalize(updater.parse_ripe(gapped_ripe(2)))
        rendered = [str(network) for network in networks]
        self.assertEqual(rendered, ["51.0.0.0/19", "51.0.64.0/19"])
        self.assertFalse(updater.publishable(networks))
        self.assertTrue(updater.publishable(updater.normalize(updater.parse_ripe(gapped_ripe(4000)))))

    def test_sanity_accepts_either_floor_and_publish_requires_both(self):
        wide = [ipaddress.IPv4Network("51.0.0.0/8"), ipaddress.IPv4Network("52.0.0.0/8")]
        many = [ipaddress.IPv4Network((int(ipaddress.IPv4Address("51.0.0.0")) + index, 32)) for index in range(4000)]
        self.assertTrue(updater.passes_sanity(wide))
        self.assertTrue(updater.passes_sanity(many))
        self.assertFalse(updater.publishable(wide))
        self.assertFalse(updater.publishable(many))
        self.assertTrue(updater.publishable(updater.normalize(updater.parse_ripe(gapped_ripe(4000)))))

    def test_cross_check_uses_ripe_and_falls_back_to_ipdeny(self):
        ripe = gapped_ripe(4000)
        zone = gapped_zone(4000)
        cidrs, source, addresses = updater.choose_lists(ripe, zone)
        self.assertEqual(source, "ripe")
        self.assertGreaterEqual(len(cidrs), 4000)
        self.assertGreaterEqual(addresses, updater.MIN_IPS)

        cidrs, source, addresses = updater.choose_lists(None, zone)
        self.assertEqual(source, "ipdeny")
        self.assertGreaterEqual(len(cidrs), 4000)
        self.assertGreaterEqual(addresses, updater.MIN_IPS)

        cidrs, source, _addresses = updater.choose_lists("not-a-ripe-file", zone)
        self.assertEqual(source, "ipdeny")
        self.assertGreaterEqual(len(cidrs), 4000)

    def test_divergent_sources_are_not_published(self):
        with self.assertRaises(updater.SubnetUpdateError):
            updater.choose_lists(gapped_ripe(4000, "51.0.0.0"), gapped_zone(4000, "11.0.0.0"))

    def test_payload_hash_matches_text_and_main_writes_both_files(self):
        ripe = gapped_ripe(4000)
        zone = gapped_zone(4000)
        with tempfile.TemporaryDirectory() as directory:
            with mock.patch.object(updater, "fetch_first", return_value=ripe), mock.patch.object(
                updater, "fetch_text", return_value=zone
            ):
                status = updater.main(["--output-dir", directory])
            self.assertEqual(status, 0)
            text = Path(directory, "ru-subnets.txt").read_text(encoding="utf-8")
            payload = json.loads(Path(directory, "ru-subnets.json").read_text(encoding="utf-8"))
        self.assertEqual(payload["source"], "ripe")
        self.assertEqual(payload["cidr_count"], len(payload["cidrs"]))
        self.assertEqual(payload["ip_count"], updater.ip_count([ipaddress.IPv4Network(cidr) for cidr in payload["cidrs"]]))
        self.assertEqual(payload["sha256"], updater.sha256_text(text))
        self.assertTrue(text.endswith("\n"))
        self.assertEqual(
            updater.sha256_text("51.0.0.0/32\n"),
            "bc2a543dc91430f8217d97e97f7bd3902de3beb85ee81984d6e3792647e5cfd9",
        )

    def test_known_sha256_and_failed_download_does_not_write(self):
        digest = updater.sha256_text("51.0.0.0/32\n")
        self.assertEqual(digest, "bc2a543dc91430f8217d97e97f7bd3902de3beb85ee81984d6e3792647e5cfd9")
        with tempfile.TemporaryDirectory() as directory:
            with mock.patch.object(updater, "fetch_first", return_value=None), mock.patch.object(
                updater, "fetch_text", side_effect=OSError("down")
            ):
                status = updater.main(["--output-dir", directory])
            self.assertEqual(status, 1)
            self.assertFalse(Path(directory, "ru-subnets.json").exists())


if __name__ == "__main__":
    unittest.main()
