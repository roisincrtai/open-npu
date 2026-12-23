"""Pin dependency paths and install a local guard against accidental publication."""
import subprocess
import sys
from pathlib import Path


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def check(setup=False):
    for line in git("config", "-f", ".gitmodules", "--get-regexp", r"^submodule\..*\.path$").splitlines():
        key, path = line.split(maxsplit=1)
        if Path(path).parent != Path("submodules") or Path(path).is_symlink():
            raise ValueError(f"invalid submodule location {path}")
        if setup:
            git("submodule", "update", "--init", "--", path)
            git("-C", path, "remote", "set-url", "--push", "origin", "disabled://read-only")
        upstream = git("config", "-f", ".gitmodules", key[:-4]+"url")
        if (git("-C", path, "remote", "get-url", "origin") != upstream or
                git("-C", path, "remote", "get-url", "--push", "--all", "origin") != "disabled://read-only" or
                git("-C", path, "remote") != "origin" or
                git("-C", path, "rev-parse", "HEAD") != git("rev-parse", ":" + path) or
                git("-C", path, "status", "--porcelain")):
            raise RuntimeError(f"unexpected revision, changes or remote in {path}")
        print(f"{path} pinned with origin push disabled")


if __name__ == "__main__":
    check("--setup" in sys.argv)
