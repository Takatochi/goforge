#!/usr/bin/env python3
"""Generate docs/search-index.js from all HTML documentation pages for Ctrl+K instant search."""
import html
import json
import pathlib
import re


def strip_tags(raw: str) -> str:
    txt = re.sub(r"<script\b[^>]*>.*?</script>", " ", raw, flags=re.S | re.I)
    txt = re.sub(r"<style\b[^>]*>.*?</style>", " ", txt, flags=re.S | re.I)
    txt = re.sub(r"<[^>]+>", " ", txt)
    txt = html.unescape(txt)
    return re.sub(r"\s+", " ", txt).strip()


def extract_page_title(raw: str, fallback: str) -> str:
    m = re.search(r"<h1[^>]*>(.*?)</h1>", raw, flags=re.S | re.I)
    if m:
        return strip_tags(m.group(1))
    m = re.search(r"<title[^>]*>(.*?)</title>", raw, flags=re.S | re.I)
    return strip_tags(m.group(1)) if m else fallback


def main() -> None:
    docs_dir = pathlib.Path(__file__).resolve().parent.parent / "docs"
    entries = []

    for page in sorted(docs_dir.glob("*.html")):
        raw = page.read_text(encoding="utf-8")
        page_title = extract_page_title(raw, page.stem)

        # Page-level entry
        hero_p = re.search(r'<div class="(?:page-hero|hero)"[^>]*>.*?<p>(.*?)</p>', raw, flags=re.S | re.I)
        hero_snip = strip_tags(hero_p.group(1))[:160] if hero_p else page_title
        entries.append({
            "t": page_title,
            "p": page.name,
            "u": f"./{page.name}",
            "s": hero_snip,
            "k": page.stem,
        })

        # Section-level entries
        for sec in re.finditer(r'<section\s+id="([^"]+)"[^>]*>(.*?)</section>', raw, flags=re.S | re.I):
            sec_id, body = sec.group(1), sec.group(2)
            hm = re.search(r"<h2[^>]*>(.*?)</h2>", body, flags=re.S | re.I)
            sec_title = strip_tags(hm.group(1)) if hm else sec_id
            codes = sorted({strip_tags(c) for c in re.findall(r"<code[^>]*>(.*?)</code>", body, flags=re.S | re.I) if len(strip_tags(c)) <= 48})
            plain = strip_tags(re.sub(r"<pre\b[^>]*>.*?</pre>", " ", body, flags=re.S | re.I))
            if plain.startswith(sec_title):
                plain = plain[len(sec_title):].strip()
            entries.append({
                "t": sec_title,
                "p": page_title.split("—")[0].strip()[:36],
                "u": f"./{page.name}#{sec_id}",
                "s": plain[:165],
                "k": " ".join(codes[:25]),
            })

    out_path = docs_dir / "search-index.js"
    payload = "window.GOFORGE_SEARCH_INDEX = " + json.dumps(entries, ensure_ascii=False, separators=(",", ":")) + ";\n"
    out_path.write_text(payload, encoding="utf-8")
    print(f"Wrote {out_path} ({len(entries)} indexed entries across {len(list(docs_dir.glob('*.html')))} pages)")


if __name__ == "__main__":
    main()
