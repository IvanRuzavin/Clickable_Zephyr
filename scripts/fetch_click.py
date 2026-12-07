#!/usr/bin/env python3
"""
Fetch one or more MIKROE Click libraries from github.com/MikroElektronika/mikrosdk_click_v2
without downloading the whole (600+ MB) repository: uses a shallow, blob-less,
sparse git clone and only checks out the requested clicks/<name> folders.

  python scripts/fetch_click.py ipsdisplay2 [more clicks...]
  python scripts/fetch_click.py --list | grep -i display
"""
import argparse
import subprocess
import sys
from pathlib import Path

REPO_URL = "https://github.com/MikroElektronika/mikrosdk_click_v2.git"
DEFAULT_DIR = Path(__file__).resolve().parent.parent / "clicks" / "mikrosdk_click_v2"


def git(*args, cwd=None):
    subprocess.run(["git", *args], cwd=cwd, check=True)


def ensure_repo(repo: Path) -> None:
    if (repo / ".git").exists():
        return
    repo.parent.mkdir(parents=True, exist_ok=True)
    git("clone", "--depth", "1", "--filter=blob:none", "--sparse", REPO_URL, str(repo))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("clicks", nargs="*", help="click folder names, e.g. ipsdisplay2")
    ap.add_argument("--repo-dir", type=Path, default=DEFAULT_DIR)
    ap.add_argument("--list", action="store_true", help="list all available click names")
    ap.add_argument("--update", action="store_true", help="pull the latest click sources")
    args = ap.parse_args()

    ensure_repo(args.repo_dir)
    if args.list:
        out = subprocess.run(["git", "ls-tree", "--name-only", "HEAD", "clicks/"],
                             cwd=args.repo_dir, capture_output=True, text=True, check=True).stdout
        print("\n".join(p.split("/", 1)[1] for p in out.split()))
        return 0
    if args.update:
        git("pull", "--depth", "1", cwd=args.repo_dir)
    if args.clicks:
        git("sparse-checkout", "add", *[f"clicks/{c}" for c in args.clicks], cwd=args.repo_dir)
        for c in args.clicks:
            if not (args.repo_dir / "clicks" / c / f"lib_{c}").exists():
                print(f"error: click '{c}' not found (try --list)", file=sys.stderr)
                return 1
            print(f"ok: {args.repo_dir / 'clicks' / c}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
