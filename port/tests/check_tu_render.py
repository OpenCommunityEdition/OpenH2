"""Check TU frame order, split-screen detail and geometry layer submission."""

import argparse
import struct
import subprocess
from pathlib import Path


# Player windows, Havok update memory, repeat, captured window, texture
# camera view and window arrangement. End on one player to check reset.
FRAMES = (
    (1, 0, 0, -1, 0, 0),
    (2, 1, 0, 1, 0, 1),
    (3, 1, 1, 0, 1, 2),
    (4, 0, 1, -1, 1, 1),
    (1, 1, 0, -1, 0, 0),
)


def native(exe):
    inputs = [" ".join(map(str, frame)) for frame in FRAMES]
    output = subprocess.check_output([exe], input="\n".join(inputs) + "\n", text=True, timeout=15)
    return (line.split() for line in output.splitlines())


def original():
    from tu_replay import STACK, TUReplay, require

    tu = TUReplay()
    events = []
    windows, collection = STACK + 0x5000, STACK + 0x6000
    globals_address = 0xA63380
    tu.cpu.mem_write(globals_address + 16, struct.pack("<d", 1.25))

    def mark(name, event):
        tu.service(name, lambda *_: events.append(event))

    def begin(parameters, *_):
        kind, time = struct.unpack("<i4xd", tu.cpu.mem_read(parameters, 16))
        require((kind, time) == (3, 1.25), "unexpected TU frame parameters")
        events.append("begin")

    def camera(window, *_):
        index, = tu.words(window + 4)
        events.append(f"camera{index}")
        return index == capture

    def player(window, texture, *_):
        kind, index = tu.words(window, 2)
        require(not (kind or texture), "unexpected TU player window")
        events.append(f"player{index}")

    tu.service("is_havok_update_memory_initialized", lambda *_: active)
    mark("havok_memory_update_dispose", "dispose")
    mark("havok_memory_update_initialize", "initialize")
    tu.service("visibility_collection_get_global_camera_collection", lambda *_: collection)
    mark("render_submit_profile_reset", "profile")
    mark("render_update_debug_commands", "debug")
    mark("rasterizer_memory_reset", "memory")
    mark("render_visibility_reset_visible_clusters_for_frame", "clusters")
    tu.service("rasterizer_frame_begin", begin)
    mark("user_interface_render_begin", "ui")
    tu.service("render_texture_camera_window", camera)
    tu.service("rasterizer_occlusion_player_window_begin", lambda index, *_: events.append(f"occlusion{index}"))
    tu.service("render_player_window", player)
    mark("rasterizer_occlusion_player_window_end", "end-occlusion")
    mark("render_nonplayer_window", "console")
    mark("user_interface_render_end", "end-ui")
    mark("rasterizer_postprocess_frame", "postprocess")
    mark("rasterizer_frame_end", "end")
    for count, active, repeat, capture, view, arrangement in FRAMES:
        events.clear()
        tu.cpu.mem_write(0xB30A14, bytes([view]))  # g_render_texture_camera_view
        tu.cpu.mem_write(collection + 1, bytes([repeat]))
        for index in range(count):
            tu.cpu.mem_write(windows + index * 0x118, struct.pack("<iii", 0, index, index))
        tu.cpu.mem_write(windows + count * 0x118, struct.pack("<iii", 1, -1, -1))
        tu.run("render_frame", 3, count + 1, count, arrangement, windows)
        kind, frame_index = tu.words(globals_address, 2)
        require(kind == 0, "TU frame still active")
        layout, players = tu.words(globals_address + 24, 2)
        yield [*events, str(frame_index), str(players), str(layout)]

        tu.run("render_compute_split_screen_lod_parameters", count, 0)
        lod = struct.unpack("<i6Bxxff", tu.cpu.mem_read(0xA6336C, 20))
        scale, = struct.unpack("<f", tu.cpu.mem_read(0x982ACC, 4))
        yield [*lod, scale]

    tu.service("render_layer_begin", lambda layer, *_: events.append(f"layer{layer}") or enabled)
    mark("render_layer_draw", "draw")
    mark("render_layer_end", "end")
    for enabled in (0, 1):
        for layer in range(25):
            events.clear()
            tu.run("render_scene_geometry", 0, layer, 0xFFFFFFFF)
            yield list(events)


def check_scenes():
    from tu_replay import TUReplay, require

    tu = TUReplay()
    events = []

    # Observe layer order without invoking the individual renderers.
    for name in (
        "render_decals", "render_lightmap_shadows", "render_lights_new", "rasterizer_set_stencil_mode",
        "render_sky", "rasterizer_fog_draw_fullscreen_atmospheric_fog", "render_water@c_water_renderer",
        "rasterizer_fog_draw_fullscreen_patchy_fog", "lights_submit_lens_flares", "render_sky_submit_lens_flares",
        "render_submit_lens_flare_occlusion_tests", "liquid_render_submit_all", "render_weather@c_weather_renderer",
        "game_engine_render", "render_contrails_normal", "rasterizer_transparent_geometry_draw",
        "rasterizer_transparent_geometry_stop", "render_visible_sections@c_first_person_model_renderer",
        "render_lit_sections@c_first_person_model_renderer", "render_transparency@c_first_person_model_renderer",
        "rasterizer_occlusion_update_visibility_test_results", "render_debug_decal_recent_instances",
        "rasterizer_render_debug", "render_section_visibility_get_model_group_count", "players_user_is_active",
        "director_get_perspective",
    ):
        tu.service(name, lambda *_: 0)
    tu.service("layer_is_empty@c_render_primitive_list", lambda *_: 0, pop=4)
    tu.service("rasterizer_ui_progress_draw", lambda *_: progress)
    tu.service("game_engine_suppress_render_scene", lambda *_: suppress)
    tu.service("rasterizer_scene_begin", lambda *_: events.append("begin"))
    tu.service("render_submit_create_visible_render_primitives", lambda *_: events.append("submit"))
    tu.service("render_layer_begin", lambda layer, *_: events.append(layer) or 1)
    tu.service("render_layer_draw", lambda *_: events.append("draw"))
    tu.service("render_layer_end", lambda *_: events.append("end"))
    tu.service("rasterizer_postprocess_scene", lambda *_: events.append("postprocess"))
    tu.service("rasterizer_scene_end", lambda *_: events.append("finish"))

    # Scene type, depth range, progress, suppression, layers and postprocessing.
    opaque = [1, 3, 5, 8, 20, 7, 2]
    cases = (
        (1, 0, 0, 0, opaque + [16, 6, 15, 17], True),
        (1, 2, 0, 0, opaque + [6, 15], False),
        (2, 0, 0, 0, opaque + [15], False),
        (5, 0, 0, 0, [], False),
        (0, 0, 0, 0, [1, 3, 5, 2, 16, 6, 15, 17], True),
        (1, 0, 1, 0, [], False),
        (1, 0, 0, 1, [], False),
    )
    for scene, depth, progress, suppress, layers, postprocess in cases:
        events.clear()
        tu.run("render_scene", scene, 1, 1, 1, 0, depth, 0)
        expected = ["begin"]
        if not (progress or suppress):
            expected.append("submit")
        for layer in layers:
            expected.extend([layer, "draw", "end"])
        if postprocess:
            expected.append("postprocess")
        expected.append("finish")
        require(events == expected, f"scene {scene} depth {depth}: expected {expected}, got {events}")
    print(f"TU verified layer order in {len(cases)} scene calls")


def check(results):
    for frame, (count, active, repeat, capture, view, arrangement) in enumerate(FRAMES, 1):
        expected = ["dispose"] if active else []
        expected.extend(["profile", "debug", "memory"])
        if not repeat:
            expected.append("clusters")
        expected.extend(["begin", "ui"])
        for index in range(count):
            expected.append(f"camera{index}")
            if not view or index != capture:
                expected.extend([f"occlusion{index}", f"player{index}", "end-occlusion"])
        expected.extend(["console", "end-ui", "postprocess", "end"])
        if active:
            expected.append("initialize")
        expected.extend(map(str, (frame, count, arrangement)))
        observed = next(results)
        if expected != observed:
            raise ValueError(f"frame {frame}: expected {expected}, got {observed}")

        # Maximum detail, shadows, split lights, environment, overlays,
        # bloom, decorators, object pixel scale, window scale and mip scale.
        lod = (3, 0, 1, 0, 0, 0, 0, 0.8, 0.5, 0.3)
        if count == 1:
            lod = (4, 1, 0, 1, 1, 1, 1, 1, 1, 0.85)
        elif count == 4:
            lod = (2, 0, 1, 0, 0, 0, 0, 0.7, 0.25, 0.25)
        values = next(results)
        if struct.pack("<10f", *map(float, values)) != struct.pack("<10f", *lod):
            raise ValueError(f"detail for {count} players: expected {lod}, got {values}")

    for enabled in (False, True):
        for layer in range(25):
            expected = [] if layer == 23 else [f"layer{layer}"]
            if enabled and expected:
                expected.extend(["draw", "end"])
            observed = next(results)
            if expected != observed:
                raise ValueError(f"layer {layer}: expected {expected}, got {observed}")
    if next(results, None) is not None:
        raise ValueError("unexpected TU render output")
    print("TU verified five frame and detail transitions and 50 geometry layer decisions")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", nargs="?", type=Path)
    args = parser.parse_args()
    if not args.exe:
        check_scenes()
    check(native(args.exe) if args.exe else original())
