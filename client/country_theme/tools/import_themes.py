import ast
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
CATALOG = ROOT / "catalog" / "themes.json"

ENGLISH = {
    "default": "Amnezia",
    "se": "Sweden",
    "us": "United States",
    "at": "Austria",
    "kz": "Kazakhstan",
    "nl": "Netherlands",
    "ru": "Russia",
    "pl": "Poland",
    "de": "Germany",
    "fr": "France",
    "gb": "United Kingdom",
    "fi": "Finland",
    "in": "India",
    "il": "Israel",
    "hk": "Hong Kong",
    "gl": "Greenland",
    "dk": "Denmark",
    "no": "Norway",
    "ee": "Estonia",
    "be": "Belgium",
    "ie": "Ireland",
    "lu": "Luxembourg",
    "ch": "Switzerland",
    "bg": "Bulgaria",
    "hu": "Hungary",
    "md": "Moldova",
    "ro": "Romania",
    "sk": "Slovakia",
    "ua": "Ukraine",
    "cz": "Czechia",
    "al": "Albania",
    "gr": "Greece",
    "es": "Spain",
    "it": "Italy",
    "cy": "Cyprus",
    "pt": "Portugal",
    "rs": "Serbia",
    "si": "Slovenia",
    "hr": "Croatia",
    "az": "Azerbaijan",
    "ge": "Georgia",
    "ae": "United Arab Emirates",
    "tr": "Turkey",
    "uz": "Uzbekistan",
    "kr": "South Korea",
    "jp": "Japan",
    "vn": "Vietnam",
    "id": "Indonesia",
    "my": "Malaysia",
    "sg": "Singapore",
    "th": "Thailand",
    "ph": "Philippines",
    "ar": "Argentina",
    "br": "Brazil",
    "ca": "Canada",
    "co": "Colombia",
    "mx": "Mexico",
    "pe": "Peru",
    "cl": "Chile",
    "eg": "Egypt",
    "ng": "Nigeria",
    "za": "South Africa",
    "au": "Australia",
    "nz": "New Zealand",
    "by": "Belarus",
    "lt": "Lithuania",
    "lv": "Latvia",
    "kg": "Kyrgyzstan",
    "tj": "Tajikistan",
    "tm": "Turkmenistan",
    "am": "Armenia",
    "sa": "Saudi Arabia",
    "tw": "Taiwan",
    "cn": "China",
    "is": "Iceland",
}

CASES = {
    "Svecia": "se",
    "Вена-2": "at",
    "Kazahi": "kz",
    "Питер": "ru",
    "Frankfurt-1": "de",
    "Германия-1": "de",
    "Amsterdam": "nl",
    "Netherlands": "nl",
    "NL": "nl",
    "Нидерланды": "nl",
    "London": "gb",
    "UK-2": "gb",
    "Варшава": "pl",
    "Paris": "fr",
    "Helsinki": "fi",
    "Нью-Дели": "in",
    "Тель-Авив": "il",
    "Гонконг": "hk",
    "Charlotte": "us",
    "USA-1": "us",
    "DE": "de",
    "Japan": "jp",
    "Ukraine": "ua",
    "Токио-1": "jp",
    "Dubai": "ae",
    "Sydney": "au",
    "Неделя-тест": "",
    "Swedbank": "",
    "test1": "",
    "": "",
}


def literal_assign(tree, name):
    for node in tree.body:
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name) and target.id == name:
                    return ast.literal_eval(node.value)
    raise SystemExit(f"missing {name}")


def glow_hex(value):
    match = re.fullmatch(
        r"rgba\((\d+),(\d+),(\d+),([0-9.]+)\)",
        value.replace(" ", ""),
    )
    if not match:
        raise SystemExit(f"bad glow {value}")
    red, green, blue, alpha = match.groups()
    channel = lambda item: max(0, min(255, int(item)))
    alpha_byte = max(0, min(255, round(float(alpha) * 255)))
    return f"#{alpha_byte:02x}{channel(red):02x}{channel(green):02x}{channel(blue):02x}"


def with_iso(code, keywords):
    words = list(keywords)
    if code != "default" and code not in words:
        words.append(code)
    return words


def detect(text, themes, flag_only):
    folded = (text or "").lower()
    for entry in list(themes) + list(flag_only):
        for word in entry["keywords"]:
            if len(word) <= 4:
                if re.search(rf"(?<!\w){re.escape(word)}(?!\w)", folded):
                    return entry["code"]
            elif word in folded:
                return entry["code"]
    return ""


def save_jpeg(source, dest, max_width, quality):
    image = Image.open(source).convert("RGB")
    image.thumbnail((max_width, max_width), Image.Resampling.LANCZOS)
    dest.parent.mkdir(parents=True, exist_ok=True)
    image.save(dest, "JPEG", quality=quality, optimize=True, progressive=True)


def quantize_png(source, dest, height):
    if source.suffix.lower() == ".svg":
        dest.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            ["rsvg-convert", "-h", str(height), "-o", str(dest), str(source)],
            check=True,
        )
        image = Image.open(dest)
    else:
        image = Image.open(source).convert("RGBA")
        resized = round(image.width * (height / image.height))
        image = image.resize((max(1, resized), height), Image.Resampling.LANCZOS)
        dest.parent.mkdir(parents=True, exist_ok=True)
        image.save(dest, "PNG", optimize=True)
    temporary = dest.with_suffix(".quant.png")
    result = subprocess.run(
        ["pngquant", "--force", "--quality", "60-90", "--output", str(temporary), "256", str(dest)],
        check=False,
    )
    if result.returncode == 0 and temporary.stat().st_size < dest.stat().st_size:
        temporary.replace(dest)
    else:
        temporary.unlink(missing_ok=True)


def directory_size(path):
    return sum(item.stat().st_size for item in path.rglob("*") if item.is_file())


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: import_themes.py /path/to/amnezia-monitor")
    source_root = Path(sys.argv[1])
    tree = ast.parse((source_root / "theme.py").read_text(encoding="utf-8"))
    themes_src = literal_assign(tree, "THEMES")
    keywords_src = literal_assign(tree, "KEYWORDS")
    names_src = literal_assign(tree, "COUNTRY_NAMES")
    if len(themes_src) != 64:
        raise SystemExit(f"expected 64 themes, got {len(themes_src)}")

    backgrounds = ASSETS / "backgrounds"
    heroines = ASSETS / "heroines"
    flags = ASSETS / "flags"
    for folder in (backgrounds, heroines, flags):
        if folder.exists():
            shutil.rmtree(folder)
        folder.mkdir(parents=True)

    themes = []
    for code, (name_ru, accent, accent2, glow) in themes_src.items():
        save_jpeg(
            source_root / "theme_assets" / "backgrounds" / f"bg_{code}.webp",
            backgrounds / f"bg_{code}.jpg",
            1280,
            82,
        )
        quantize_png(
            source_root / "theme_assets" / "heroines" / f"heroine_{code}.webp",
            heroines / f"heroine_{code}.png",
            500,
        )
        flag = ""
        if code != "default":
            quantize_png(source_root / "theme_assets" / "flags" / f"{code}.svg", flags / f"{code}.png", 480)
            flag = f"qrc:/country_theme/flags/{code}.png"
        themes.append(
            {
                "code": code,
                "nameRu": name_ru if code != "default" else "Amnezia",
                "nameEn": ENGLISH[code],
                "accent": accent,
                "accent2": accent2,
                "glow": glow_hex(glow),
                "background": f"qrc:/country_theme/backgrounds/bg_{code}.jpg",
                "heroine": f"qrc:/country_theme/heroines/heroine_{code}.png",
                "flag": flag,
                "keywords": with_iso(code, keywords_src.get(code, [])),
                "gallery": code != "default",
            }
        )

    flag_only = []
    for code, name_ru in names_src.items():
        quantize_png(source_root / "theme_assets" / "flags" / f"{code}.svg", flags / f"{code}.png", 480)
        flag_only.append(
            {
                "code": code,
                "nameRu": name_ru,
                "nameEn": ENGLISH[code],
                "flag": f"qrc:/country_theme/flags/{code}.png",
                "keywords": [code],
            }
        )

    for name, expected in CASES.items():
        found = detect(name, themes, flag_only)
        if found != expected:
            raise SystemExit(f"detect {name!r} -> {found!r}, expected {expected!r}")

    gallery = [item for item in themes if item["gallery"]]
    if len(gallery) != 63:
        raise SystemExit(f"expected 63 gallery countries, got {len(gallery)}")

    total = directory_size(ASSETS)
    if total > 15 * 1024 * 1024:
        for code in themes_src:
            save_jpeg(
                source_root / "theme_assets" / "backgrounds" / f"bg_{code}.webp",
                backgrounds / f"bg_{code}.jpg",
                1024,
                76,
            )
        total = directory_size(ASSETS)
    if total > 16 * 1024 * 1024:
        raise SystemExit(f"assets are {total / 1024 / 1024:.1f} MB")

    shutil.copyfile(
        source_root / "theme_assets" / "flags" / "LICENSE-flag-icons.txt",
        flags / "LICENSE-flag-icons.txt",
    )
    CATALOG.parent.mkdir(parents=True, exist_ok=True)
    CATALOG.write_text(
        json.dumps({"themes": themes, "flagOnly": flag_only}, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    print(f"themes={len(themes)} gallery={len(gallery)} flagOnly={len(flag_only)} bytes={total}")


if __name__ == "__main__":
    main()
