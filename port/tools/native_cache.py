"""Opt-in local compiler cache for the TU x86 inventory only."""

import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path


def configure(directory, cache_dir, compiler, release):
    if cache_dir is None:
        return [], None

    # Never inherit remote storage, relaxed dependency checks or compiler wrappers.
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("CCACHE_")}
    mode = "release" if release else "debug"
    env.update(CCACHE_CONFIGPATH=str(directory / "ccache.conf"),
               CCACHE_STATSLOG=str(directory / "ccache.stats"),
               CCACHE_NAMESPACE=f"tu15-{sys.platform}-x86-{mode}",
               CCACHE_MAXSIZE="128MiB", CCACHE_NODIRECT="1")
    launcher = shutil.which("ccache")
    clang = shutil.which(compiler)
    if launcher and clang:
        try:
            cache = cache_dir.resolve() / "openh2-tu-x86"
            env["CCACHE_DIR"] = str(cache)
            version = subprocess.check_output([launcher, "--version"], text=True, env=env)
            if version.partition("\n")[0] == "ccache version 4.14.4":
                if cache.resolve() != cache:
                    raise OSError("Expected a dedicated local cache directory")
                cache.mkdir(parents=True, exist_ok=True)
                # A compiler alias to ccache is common on Linux. Let ccache
                # identify the actual compiler it dispatches to in that case.
                if os.path.samefile(launcher, clang):
                    env["CCACHE_COMPILERCHECK"] = "content"
                    return [launcher], env
                # Hash the selected compiler once per configuration.
                digest = hashlib.sha256()
                with Path(clang).open("rb") as stream:
                    for block in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(block)
                env["CCACHE_COMPILERCHECK"] = "string:" + digest.hexdigest()
                return [launcher], env
        except (OSError, subprocess.CalledProcessError):
            pass
    print("Local cache unavailable. Check the directory, Clang and ccache 4.14.4. Compiling directly.")
    return [], None
