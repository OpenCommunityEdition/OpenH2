#!/usr/bin/env python3
"""Build the x86 desktop host, TU 1.5 game or isolated verification checks."""

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PORT = Path(__file__).resolve().parent
sys.path.insert(0, str(PORT / "tools"))
from check_x86 import check_image, compiler, sep27_section
from libraries import BUILD, make
from native_sources import HOST, MANIFEST


def build_host():
    flags = [*compiler(), "-std=c++17", "-O2", "-msse2", "-Wall", "-Wextra", "-Werror", "-fuse-ld=lld"]
    windows = sys.platform == "win32"
    output = BUILD / ("windows" if windows else "linux")
    sdl, vulkan, library, runtime = make(output)
    check_image(runtime, sys.platform)
    flags.append("-Wl,/subsystem:console" if windows else "-Wl,-rpath,$ORIGIN")
    exe = output / ("desktop_host.exe" if windows else "desktop_host")
    subprocess.run([*flags, "-I", sdl / "include", "-I", vulkan / "include", "-I", "src", "-I", "include",
                    *HOST, "tests/desktop_host.cpp", "tests/offline.cpp", library, "-o", exe], cwd=PORT, check=True)
    check_image(exe, sys.platform)
    shutil.copyfile(runtime, output / runtime.name)
    shutil.copyfile(sdl / "LICENSE.txt", output / "SDL3-LICENSE.txt")
    shutil.copytree(vulkan / "LICENSES", output / "Vulkan-Headers-LICENSES", dirs_exist_ok=True)
    print(exe)


def check_memory():
    # Compile the allocator as a complete game unit. Isolate callers that
    # otherwise require file I/O, online services and all eight map subsystems.
    state = "saved_games/game_state_xbox.cpp"
    main_game = "main/main_game.cpp"
    callers = [
        sep27_section("game/game.h", "enum e_game_mode\n", "\n};"),
        sep27_section("game/game.h", "enum e_game_simulation_type\n", "\n};"),
        sep27_section(main_game, "struct s_map_memory_configuration_procs\n", "\n};"),
        sep27_section("saved_games/game_state.cpp", "enum\n{\n\tk_game_state_cpu_size", "\n};"),
        sep27_section("tag_files/files.h", "struct s_file_handle\n{", "\n};"),
        sep27_section(state, "#define THIS_FILE", "\n"),
        sep27_section(state, "struct s_xbox_game_state_globals\n{", "\n};"),
        sep27_section(state, "static s_xbox_game_state_globals xbox_game_state_globals;",
                      "\n\txbox_game_state_globals.buffer_allocated = false;\n}"),
    ]
    configuration = [
        sep27_section(main_game, "static e_map_memory_configuration compute_desired_map_memory_configuration("
                      "game_options const *options)\n{", "\n}"),
        sep27_section(main_game, "static void main_game_configure_map_memory(game_options const *options)\n{", "\n}"),
    ]
    windows = sys.platform == "win32"
    platform = "windows" if windows else "linux"
    source = PORT.parent / "versions/02.09.27.09809/source"
    files = MANIFEST["sep27_memory"]
    flags = [*compiler(), "-std=c++17", "-O2", "-msse2", "-fms-extensions", "-fasm-blocks",
             "-fno-operator-names", "-DOPENH2_NATIVE", "-D_XBOX", "-I", "include", "-I", "src", "-I", source]
    if windows:
        flags.append("-Wl,/largeaddressaware")
    with tempfile.TemporaryDirectory() as temp:
        directory = Path(temp)
        (directory / "memory_callers.inc").write_text("\n".join(callers), encoding="utf-8")
        (directory / "map_configuration.inc").write_text("\n".join(configuration), encoding="utf-8")
        exe = directory / ("physical_memory.exe" if windows else "physical_memory")
        subprocess.run([*flags, "-fuse-ld=lld", "-I", directory, *files,
                        f"src/{platform}/physical_pages.cpp", "tests/physical_memory.cpp", "-o", exe],
                       cwd=PORT, check=True)
        check_image(exe, sys.platform)
        subprocess.run([exe], cwd=directory, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["host", "memory", "game", "verify-sep27"])
    parser.add_argument("--report-only", action="store_true", help="inventory TU 1.5 compilation and linking without installing a game")
    parser.add_argument("--check-release", action="store_true", help="also exercise isolated TU callers without assertions")
    parser.add_argument("--cache-dir", type=Path, help="use an isolated local ccache for the TU inventory")
    parser.add_argument("--previous", type=Path, help="compare with a previous game report")
    parser.add_argument("--test-vulkan", action="store_true", help="require real presentation in the entry check")
    args = parser.parse_args()
    if args.cache_dir is not None and (args.target != "game" or not args.report_only):
        parser.error("--cache-dir requires game --report-only")
    if args.check_release and (args.target != "game" or not args.report_only):
        parser.error("--check-release requires game --report-only")
    if args.test_vulkan and args.target != "verify-sep27":
        parser.error("--test-vulkan requires verify-sep27")
    if args.target in ("game", "verify-sep27"):
        from native_game import build_game
        verify = args.target == "verify-sep27"
        build_game(args.report_only or verify, args.previous, args.test_vulkan,
                   verify_sep27=verify, check_release=args.check_release, cache_dir=args.cache_dir)
    elif args.report_only or args.previous:
        parser.error("report options require the game target")
    elif args.target == "memory":
        check_memory()
    else:
        build_host()
