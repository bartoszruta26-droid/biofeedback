"""Check the user-local Linux CI tar.gz without extracting or running it.

Usage: python3 tests/linux_bundle_acceptance.py path/to/biofeedback-linux-….tar.gz
This checks archive layout and modes, not binary compatibility or installation.
"""
import argparse
import sys
import tarfile


ROOT = "biofeedback-linux"
EXECUTABLES = {"biofeedback", "run.sh", "install.sh", "uninstall.sh"}
REGULAR = EXECUTABLES | {"README.txt", "biofeedback.desktop.in", "runtime-dependencies.txt"}
DIRECTORIES = {"config", "data", "resources"}


def problems(archive):
    """Yield errors for the fixed paths produced by the Desktop workflow."""
    required = {f"{ROOT}/{p}" for p in REGULAR | DIRECTORIES} | {ROOT}
    records = {}
    with tarfile.open(archive, "r:gz") as bundle:
        for member in bundle:
            if member.name not in required:
                continue
            if member.name in records:
                yield f"{member.name}: duplicate entry"
            records[member.name] = member

    for path in sorted(required):
        member = records.get(path)
        if member is None:
            yield f"{path}: missing"
            continue
        leaf = path.rsplit("/", 1)[-1]
        if leaf in DIRECTORIES or path == ROOT:
            if not member.isdir():
                yield f"{path}: not a directory"
        elif not member.isfile() or not member.size:
            yield f"{path}: not a nonempty regular file"
        elif leaf in EXECUTABLES and not member.mode & 0o100:
            yield f"{path}: owner execute bit missing"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("archive")
    args = parser.parse_args()
    try:
        errors = list(problems(args.archive))
    except (tarfile.TarError, OSError, EOFError) as error:
        errors = [f"Unable to inspect archive: {error}"]
    if errors:
        for error in errors:
            print(error, file=sys.stderr)
        return 1
    print("User-local Biofeedback archive: expected paths and file modes verified.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
