#!/usr/bin/env python3
"""Convert the documentation of one branch checkout into GitHub Wiki pages.

    python scripts/docs_to_wiki.py <checkout> <branch> <wiki-dir> [--home]

Pages are named <branch>-<path>, e.g. dev-examples-smartshunt-hex, so main and
dev live side by side. --home writes Home.md, _Sidebar.md and _Footer.md with
the navigation of every branch found in <wiki-dir>/.branches. Run the
generators of docs/ (entities, HEX presets) before.

The wiki renders GitHub Markdown, so the MkDocs extensions are rewritten:
admonitions become quotes or <details>, content tabs become headings,
snippets are inlined, icons and attribute lists are dropped, links to pages
become wiki links and images point to raw.githubusercontent.com. Exits
non-zero when a construct is left over or a link points to a missing page.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path, PurePosixPath
import re
import sys

import yaml

REPO = "KinDR007/VictronMPPT-ESPHOME"
SITE = "https://kindr007.github.io/VictronMPPT-ESPHOME/"
ADMONITION = re.compile(r'^(!!!|\?\?\?\+?)\s+(\w+)(?:\s+"([^"]*)")?\s*$')
TAB = re.compile(r'^===\+?\s+"([^"]*)"\s*$')
SNIPPET = re.compile(r'^--8<--\s+"([^"]+)"\s*$')
FENCE = re.compile(r"^(\s*)(```+|~~~+)(.*)$")
LINK = re.compile(r'(!?)\[([^\]]*)\]\(([^)\s]+)(\s+"[^"]*")?\)')
HTML_SRC = re.compile(r'(<img[^>]*\ssrc=")([^"]+)(")')
ICON = re.compile(r":(?:material|octicons|fontawesome)-[\w-]+:(?:\{[^}]*\})?")
# MkDocs attribute list: { .class #id key="value" }, not ${substitution}
_ATTR_ITEM = r'(?:[.#][\w-]+|\w+=(?:"[^"]*"|[^\s}]+))'
ATTR = re.compile(r"\{\s*" + _ATTR_ITEM + r"(?:\s+" + _ATTR_ITEM + r")*\s*\}")
GRID = re.compile(r'^\s*</?div(\s+class="grid cards"\s+markdown)?\s*>\s*$')


def slug(path: PurePosixPath) -> str:
    return str(path.with_suffix("")).replace("/", "-")


def page_name(branch: str, path: PurePosixPath) -> str:
    return f"{branch}-{slug(path)}"


def dedent(lines: list[str]) -> list[str]:
    return [line[4:] if line.startswith("    ") else line.lstrip() for line in lines]


def block(lines: list[str], i: int) -> tuple[list[str], int]:
    """The indented block after line i-1: lines indented by 4 or blank."""
    out = []
    while i < len(lines) and (lines[i].startswith("    ") or not lines[i].strip()):
        out.append(lines[i])
        i += 1
    while out and not out[-1].strip():
        out.pop()
        i -= 1
    return dedent(out), i


class Converter:
    def __init__(self, root: Path, branch: str):
        self.root = root
        self.docs = root / "docs"
        self.branch = branch
        self.pages = {
            PurePosixPath(p.relative_to(self.docs).as_posix())
            for p in self.docs.rglob("*.md")
        }
        self.problems: list[str] = []

    def url(self, target: str, page: PurePosixPath, image: bool) -> str:
        """Rewrite a link of a page to a wiki page or a GitHub URL."""
        if re.match(r"^(https?:|mailto:|#)", target):
            return target
        path, _, anchor = target.partition("#")
        resolved = PurePosixPath(
            "/".join(_normalise((page.parent / path).as_posix().split("/")))
        )
        if path.endswith(".md"):
            if resolved not in self.pages:
                self.problems.append(f"{page}: link to missing page {target}")
            name = page_name(self.branch, resolved)
            return f"{name}#{anchor}" if anchor else name
        if path.endswith("/") or not path:
            # A directory link of the site, e.g. examples/
            index = resolved / "index.md"
            if index in self.pages:
                return page_name(self.branch, index)
        kind = "raw" if image else "blob"
        prefix = (
            f"https://raw.githubusercontent.com/{REPO}/{self.branch}"
            if kind == "raw"
            else f"https://github.com/{REPO}/blob/{self.branch}"
        )
        return f"{prefix}/docs/{resolved}" + (f"#{anchor}" if anchor else "")

    def inline(self, line: str, page: PurePosixPath) -> str:
        line = ICON.sub("", line)
        line = LINK.sub(
            lambda m: f"{m[1]}[{m[2]}]({self.url(m[3], page, bool(m[1]))}{m[4] or ''})",
            line,
        )
        line = HTML_SRC.sub(lambda m: m[1] + self.url(m[2], page, True) + m[3], line)
        # Attribute lists after links, images and headings
        return re.sub(r"(?<=[)\w>])\s*" + ATTR.pattern, "", line).rstrip()

    def snippet(self, name: str, page: PurePosixPath, indent: str) -> list[str]:
        src = self.root / name
        if not src.is_file():
            self.problems.append(f"{page}: snippet {name} not found")
            return []
        return [
            indent + line
            for line in src.read_text(encoding="utf-8").rstrip("\n").splitlines()
        ]

    def cards(
        self, lines: list[str], i: int, page: PurePosixPath
    ) -> tuple[int, list[str]]:
        """A grid of cards as a list: [title](link): text (boards)."""
        items: list[list[str]] = []
        while i < len(lines) and not GRID.match(lines[i]):
            if lines[i].startswith("-"):
                items.append([lines[i][1:].strip()])
            elif lines[i].strip() and items and lines[i].strip() != "---":
                items[-1].append(lines[i].strip())
            i += 1
        out = []
        for item in items:
            title = ICON.sub("", item[0]).strip().strip("*").strip()
            link = next((m for t in item if (m := LINK.search(t))), None)
            text = [
                t
                for t in item[1:]
                if not LINK.search(t) and not t.startswith("<small>")
            ]
            small = next((t for t in item if t.startswith("<small>")), "")
            head = (
                f"[{title}]({self.url(link[3], page, False)})"
                if link
                else f"**{title}**"
            )
            out.append(f"- **{head}**: {' '.join(text)} {small}".rstrip())
        return i + 1, out + [""]

    def convert(self, lines: list[str], page: PurePosixPath) -> list[str]:
        out: list[str] = []
        i = 0
        fence = None
        while i < len(lines):
            line = lines[i]
            m = FENCE.match(line)
            if fence:
                if m and m[2].startswith(fence):
                    fence = None
                    out.append(line)
                elif sm := SNIPPET.match(line.strip()):
                    out += self.snippet(
                        sm[1], page, line[: len(line) - len(line.lstrip())]
                    )
                else:
                    out.append(line)
                i += 1
                continue
            if m:
                fence = m[2]
                lang = m[3].split()[0] if m[3].strip() else ""
                out.append(f"{m[1]}{m[2]}{lang}")
                i += 1
                continue
            if GRID.match(line) and "grid" in line:
                i, cards = self.cards(lines, i + 1, page)
                out += cards
                continue
            if GRID.match(line):
                i += 1
                continue
            if sm := SNIPPET.match(line.strip()):
                out += self.snippet(sm[1], page, "")
                i += 1
                continue
            if am := ADMONITION.match(line):
                kind, title = am[2], am[3]
                body, i = block(lines, i + 1)
                body = self.convert(body, page)
                title = title if title is not None else kind.capitalize()
                if am[1].startswith("???"):
                    out += [
                        f"<details><summary>{title}</summary>",
                        "",
                        *body,
                        "",
                        "</details>",
                    ]
                else:
                    head = f"**{title}**" if title else ""
                    out += [
                        f"> {head}".rstrip(),
                        ">",
                        *[f"> {b}".rstrip() for b in body],
                    ]
                continue
            if tm := TAB.match(line):
                body, i = block(lines, i + 1)
                out += [f"**{tm[1]}**", "", *self.convert(body, page)]
                continue
            out.append(self.inline(line, page))
            i += 1
        return out

    def page(self, path: PurePosixPath) -> str:
        text = (self.docs / path).read_text(encoding="utf-8")
        text = re.sub(r"<!--.*?-->\n?", "", text, flags=re.DOTALL)
        body = self.convert(text.splitlines(), path)
        site = SITE if self.branch == "main" else f"{SITE}{self.branch}/"
        url = site + ("" if path.name == "index.md" else f"{path.with_suffix('')}/")
        note = (
            f"> Branch `{self.branch}`: generated from [`docs/{path}`](https://github.com/{REPO}/blob/"
            f"{self.branch}/docs/{path}), changes made here are overwritten. "
            f"[Documentation site]({url})"
        )
        return "\n".join([note, "", *body]).rstrip() + "\n"


def _normalise(parts: list[str]) -> list[str]:
    out: list[str] = []
    for part in parts:
        if part in ("", "."):
            continue
        if part == "..":
            if out:
                out.pop()
        else:
            out.append(part)
    return out


class _AnyTag(yaml.SafeLoader):
    pass


_AnyTag.add_multi_constructor("", lambda loader, suffix, node: None)


def nav(root: Path) -> list:
    config = yaml.load(
        (root / "mkdocs.yml").read_text(encoding="utf-8"), Loader=_AnyTag
    )
    return config.get("nav", [])


def nav_lines(items: list, branch: str, depth: int = 0) -> list[str]:
    out = []
    for item in items:
        if isinstance(item, str):
            continue  # section index page, linked by the section title
        ((title, value),) = item.items()
        pad = "  " * depth
        if isinstance(value, str):
            out.append(f"{pad}- [[{title}|{page_name(branch, PurePosixPath(value))}]]")
        else:
            index = next((v for v in value if isinstance(v, str)), None)
            label = (
                f"[[{title}|{page_name(branch, PurePosixPath(index))}]]"
                if index
                else title
            )
            out.append(f"{pad}- {label}")
            out += nav_lines(value, branch, depth + 1)
    return out


def write_home(wiki: Path) -> None:
    branches = json.loads((wiki / ".branches").read_text())
    order = sorted(branches, key=lambda b: (b != "main", b))
    titles = {"main": "main (release)", "dev": "dev (next release)"}
    home = [
        "# VictronMPPT-ESPHOME",
        "",
        (
            "ESPHome component to monitor Victron devices via VE.Direct. This wiki is generated "
            f"from the `docs/` folder of the [repository](https://github.com/{REPO}) for each "
            "branch; edit the documentation there."
        ),
        "",
    ]
    sidebar = []
    for branch in order:
        title = titles.get(branch, branch)
        site = SITE if branch == "main" else f"{SITE}{branch}/"
        lines = nav_lines(branches[branch], branch)
        home += [f"## {title}", "", f"[Documentation site]({site})", "", *lines, ""]
        sidebar += [f"**{title}**", "", *lines, ""]
    (wiki / "Home.md").write_text("\n".join(home).rstrip() + "\n", encoding="utf-8")
    (wiki / "_Sidebar.md").write_text(
        "\n".join(sidebar).rstrip() + "\n", encoding="utf-8"
    )
    (wiki / "_Footer.md").write_text(
        f"Generated from the `docs/` folder of [{REPO}](https://github.com/{REPO}). "
        "Changes made in the wiki are overwritten.\n",
        encoding="utf-8",
    )


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("checkout", type=Path)
    ap.add_argument("branch")
    ap.add_argument("wiki", type=Path)
    ap.add_argument(
        "--home", action="store_true", help="also write Home, sidebar and footer"
    )
    args = ap.parse_args()
    if not (args.checkout / "docs").is_dir():
        print(f"{args.checkout}: no docs/ folder", file=sys.stderr)
        return 1
    args.wiki.mkdir(parents=True, exist_ok=True)
    conv = Converter(args.checkout, args.branch)
    for old in args.wiki.glob(f"{args.branch}-*.md"):
        old.unlink()
    for path in sorted(conv.pages):
        text = conv.page(path)
        for n, line in enumerate(text.splitlines(), 1):
            if re.match(r"^\s*(!!!|\?\?\?|===|--8<--)", line):
                conv.problems.append(f"{path}:{n}: not converted: {line.strip()}")
        (args.wiki / f"{page_name(args.branch, path)}.md").write_text(
            text, encoding="utf-8"
        )
    state = args.wiki / ".branches"
    branches = json.loads(state.read_text()) if state.exists() else {}
    branches[args.branch] = nav(args.checkout)
    state.write_text(json.dumps(branches, indent=1), encoding="utf-8")
    if args.home:
        write_home(args.wiki)
    for problem in conv.problems:
        print(problem, file=sys.stderr)
    print(f"{args.branch}: {len(conv.pages)} pages, {len(conv.problems)} problems")
    return 1 if conv.problems else 0


if __name__ == "__main__":
    sys.exit(main())
