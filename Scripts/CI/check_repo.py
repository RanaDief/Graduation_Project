#!/usr/bin/env python3
"""Repository checks that need no Unreal Engine and no LFS download.

    python3 Scripts/CI/check_repo.py

Run by the "Checks" workflow on every push and pull request; run it locally
before pushing. Exits 1 and lists the problems if any check fails.

  - Generated folders (Binaries, Intermediate, Saved, ...) are not committed.
  - Files covered by the LFS patterns in .gitattributes are stored as LFS
    pointers, not as the real binary (that happens when Git LFS is not set up).
  - No other committed file is larger than MAX_FILE_MB (it belongs in LFS).
  - .uproject, .uplugin and .json files parse.
  - No leftover merge-conflict markers in text files.

Docs: Docs/Tech/CI-CD.md
"""
import json
import os
import subprocess
import sys

MAX_FILE_MB = 10
# A Git LFS pointer is about 130 bytes; anything much bigger is the real file.
MAX_POINTER_BYTES = 1024
GENERATED_DIRS = ("Binaries/", "Intermediate/", "Saved/", "DerivedDataCache/", "Packaged/")
JSON_SUFFIXES = (".uproject", ".uplugin", ".json")
CONFLICT_MARKERS = (b"<<<<<<< ", b">>>>>>> ")
# Text checks skip big files: they are data, not something people merge by hand.
MAX_TEXT_SCAN_BYTES = 2 * 1024 * 1024


def git(*args: str) -> bytes:
    return subprocess.run(("git",) + args, check=True, capture_output=True).stdout


def split_z(output: bytes) -> list[str]:
    return [p.decode("utf-8", "surrogateescape") for p in output.split(b"\0") if p]


def blob_info(paths: list[str]) -> dict[str, tuple[str, int]]:
    """Path -> (blob id, size in bytes) for files in the index."""
    if not paths:
        return {}
    staged = git("ls-files", "-s", "-z", "--", *paths)
    ids: dict[str, str] = {}
    for entry in split_z(staged):
        meta, path = entry.split("\t", 1)
        mode, blob, _stage = meta.split()
        if mode != "160000":  # skip submodules
            ids[path] = blob
    batch = subprocess.run(("git", "cat-file", "--batch-check"), check=True, capture_output=True,
                           input="".join(f"{b}\n" for b in ids.values()).encode()).stdout.decode().splitlines()
    sizes = {line.split()[0]: int(line.split()[2]) for line in batch if line.endswith(tuple("0123456789"))}
    return {path: (blob, sizes.get(blob, 0)) for path, blob in ids.items()}


def read_blob(blob: str) -> bytes:
    return git("cat-file", "blob", blob)


def main() -> int:
    problems: list[str] = []
    files = split_z(git("ls-files", "-z"))
    lfs_files = set(split_z(git("ls-files", "-z", "--", ":(attr:filter=lfs)")))
    info = blob_info(files)

    for path in files:
        if path.startswith(GENERATED_DIRS):
            problems.append(f"{path}: generated folder is committed; remove it with 'git rm -r --cached'")

    for path in sorted(lfs_files):
        blob, size = info.get(path, ("", 0))
        if size > MAX_POINTER_BYTES:
            problems.append(f"{path}: committed as the real file ({size / 1024:.0f} KB) instead of a Git LFS pointer. "
                            "Run 'git lfs install', then 'git add --renormalize <file>' and commit")
        elif blob and not read_blob(blob).startswith(b"version https://git-lfs"):
            problems.append(f"{path}: matches an LFS pattern but is not an LFS pointer")

    for path, (blob, size) in sorted(info.items()):
        if path in lfs_files:
            continue
        if size > MAX_FILE_MB * 1024 * 1024:
            problems.append(f"{path}: {size / 1e6:.1f} MB is over {MAX_FILE_MB} MB; add its type to the LFS patterns in .gitattributes")
            continue
        if size > MAX_TEXT_SCAN_BYTES:
            continue
        data = read_blob(blob)
        if b"\0" in data[:8000]:
            continue  # binary
        if path.endswith(JSON_SUFFIXES):
            try:
                json.loads(data.decode("utf-8-sig"))
            except (ValueError, UnicodeDecodeError) as error:
                problems.append(f"{path}: invalid JSON ({error})")
        for number, line in enumerate(data.splitlines(), 1):
            # "=======" alone is also a Markdown heading underline, so only flag it in code and config.
            if line.startswith(CONFLICT_MARKERS) or (line == b"=======" and path.endswith((".ini", ".cpp", ".h", ".cs"))):
                problems.append(f"{path}:{number}: merge-conflict marker")
                break

    print(f"Checked {len(files)} files ({len(lfs_files)} in LFS).")
    if problems:
        print(f"\n{len(problems)} problem(s):")
        for problem in problems:
            print(f"  - {problem}")
            if "GITHUB_ACTIONS" in os.environ:
                print(f"::error::{problem}")
        return 1
    print("All checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
