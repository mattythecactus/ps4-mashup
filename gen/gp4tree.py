#!/usr/bin/env python3
"""Rewrite the <rootdir> block of a create-gp4 project so it matches the files.

create-gp4 only emits the standard skeleton (assets/audio, assets/fonts,
assets/images, assets/misc, assets/videos). Any other directory we add (e.g.
assets/samples) is missing from <rootdir>, and PkgTool.Core then fails with
"Sequence contains no elements" while building the PFS tree.

Usage: gen/gp4tree.py pkg.gp4
"""
import re
import sys


def main(path):
    text = open(path, encoding="utf-8").read()
    paths = re.findall(r'<file targ_path="([^"]+)"', text)
    if not paths:
        sys.exit(f"{path}: no <file> entries")

    tree = {}
    for p in paths:
        parts = p.split("/")
        node = tree
        for part in parts[:-1]:
            node = node.setdefault(part, {})

    def emit(node, indent):
        out = []
        for name in sorted(node):
            pad = "\t" * indent
            if node[name]:
                out.append(f'{pad}<dir targ_name="{name}">')
                out += emit(node[name], indent + 1)
                out.append(f"{pad}</dir>")
            else:
                out.append(f'{pad}<dir targ_name="{name}" />')
        return out

    body = "\n".join(["\t<rootdir>"] + emit(tree, 2) + ["\t</rootdir>"])
    new, n = re.subn(r"\t<rootdir>.*?</rootdir>", body, text, flags=re.S)
    if n != 1:
        sys.exit(f"{path}: could not find a single <rootdir> block")
    open(path, "w", encoding="utf-8").write(new)
    print(f"gp4tree: {len(paths)} files, {len([d for d in tree])} top-level dirs")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "pkg.gp4")
