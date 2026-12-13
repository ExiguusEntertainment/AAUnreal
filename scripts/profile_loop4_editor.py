"""Loop 4 probes for an isolated Unreal Editor session. Never save the level."""

import math
import os
import statistics
import time

import unreal


def active_world(map_name):
    return next((world for world in unreal.ObjectIterator(unreal.World)
                 if world.get_name() == map_name
                 and unreal.GameplayStatics.get_player_pawn(world, 0)), None)


def profile_surface_edits():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level = next(actor for actor in actors.get_all_level_actors()
                 if actor.get_class().get_name() == "NativeWadLevel")
    meshes = level.get_components_by_class(unreal.StaticMeshComponent)
    samples = []
    for kind, matches in (
        ("wall", lambda name: name.startswith("Side_")),
        ("floor", lambda name: name.startswith("Sector_") and name.endswith("_Floor")),
    ):
        surfaces = [mesh for mesh in meshes if matches(mesh.get_name()) and mesh.get_material(0)]
        surface = surfaces[0]
        original = surface.get_material(0)
        alternate = next(mesh.get_material(0) for mesh in surfaces if mesh.get_material(0) != original)
        samples.extend((kind, surface, original, alternate) for _ in range(6))

    results = {}
    pending = None

    def edit_on_tick(_delta):
        nonlocal pending
        now = time.perf_counter()
        if pending:
            kind, surface, original, start, synchronous = pending
            results.setdefault(kind, []).append((synchronous, (now - start) * 1000))
            surface.set_material(0, original)
            if surface.get_material(0) != original:
                raise RuntimeError(f"Could not restore {surface.get_name()}")
            pending = None
            return
        if not samples:
            if any(len(results.get(kind, [])) != 6 for kind in ("wall", "floor")):
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.log_error("Loop 4 surface edit samples are incomplete")
                return
            for kind, timings in results.items():
                sync, next_tick = zip(*timings)
                unreal.log(
                    f"Loop 4 {kind} edit: first {sync[0]:.2f} ms, repeat median "
                    f"{statistics.median(sync[1:]):.2f} ms; next Slate tick first "
                    f"{next_tick[0]:.2f} ms, repeat median {statistics.median(next_tick[1:]):.2f} ms"
                )
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log("Loop 4 surface edits complete")
            return
        kind, surface, original, alternate = samples.pop(0)
        start = time.perf_counter()
        # Match the inspector's scoped transaction and per-component edit.
        with unreal.ScopedEditorTransaction("Loop 4 surface material timing"):
            surface.modify()
            surface.set_material(0, alternate)
        synchronous = (time.perf_counter() - start) * 1000
        if surface.get_material(0) != alternate:
            raise RuntimeError(f"Material did not change on {surface.get_name()}")
        unreal.log(f"Loop 4 {kind} edited {surface.get_name()} in {synchronous:.2f} ms")
        pending = kind, surface, original, start, synchronous

    handle = unreal.register_slate_post_tick_callback(edit_on_tick)


def profile_walk(mode):
    route = [(2044, 988), (2320, 1292), (2660, 1516),
             (2320, 1292), (2044, 988), (1608, 432)] * 2
    if mode == "pie":
        editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        world_for_pawn = editor.get_game_world
    else:
        def world_for_pawn():
            return active_world("L30")

    pawn = None
    camera = None
    previous = None
    last_move = None
    frames = []
    point = 0

    def walk(_delta):
        nonlocal pawn, camera, previous, last_move, point
        now = time.perf_counter()
        if pawn is None:
            world = world_for_pawn()
            pawn = unreal.GameplayStatics.get_player_pawn(world, 0) if world else None
            if pawn is None:
                return
            camera = pawn.get_component_by_class(unreal.CameraComponent)
            last_move = now
        position = pawn.get_actor_location()
        if previous is not None and math.hypot(position.x - previous[1].x, position.y - previous[1].y) > 0.05:
            interval = 1000 * (now - previous[0])
            frames.append(interval)
            last_move = now
            if interval > 100:
                unreal.log(f"Loop 4 {mode} hitch {interval:.1f} ms at {position}; "
                           f"camera {camera.get_world_location() if camera else None}")
        previous = now, position
        x, y = route[point]
        dx, dy = x - position.x, y - position.y
        distance = math.hypot(dx, dy)
        if distance < 12:
            point += 1
            if point == len(route):
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.log(f"Loop 4 walk complete ({mode}): {len(frames)} moving frames, "
                           f"max {max(frames):.1f} ms, {sum(f > 100 for f in frames)} over 100 ms")
            return
        if now - last_move > 3:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log(f"Loop 4 walk stalled ({mode}) at waypoint {point}: {position}; "
                       f"camera {camera.get_world_location() if camera else None}")
            return
        pawn.add_movement_input(unreal.Vector(dx / distance, dy / distance, 0), 1.0)

    handle = unreal.register_slate_post_tick_callback(walk)
    if mode == "pie":
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()


def probe_stair_movement(in_pie, tight_view=False):
    corners = [
        ("west", -132, -335, 0, -1, -510, -28),
        ("east", 4, -335, 0, -1, -510, 28),
        ("west-side-low", -790, -652, 1, 0, -650, 28),
        ("west-side-high", -790, -768, 1, 0, -650, -28),
        ("east-side-low", 706, -652, -1, 0, 565, -28),
        ("east-side-high", 706, -768, -1, 0, 565, 28),
    ]
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem) if in_pie else None
    index = 0
    start_time = None
    movement = None
    pawn = None
    capture_at = None
    screenshot = None

    def step(_delta):
        nonlocal pawn, movement, start_time, index, capture_at, screenshot
        if pawn is None:
            world = editor.get_game_world() if editor else active_world("L25")
            pawn = unreal.GameplayStatics.get_player_pawn(world, 0) if world else None
            if pawn is None:
                return
            movement = pawn.get_movement_component()
        name, x, y, dx, dy, goal, corner_yaw = corners[index]
        now = time.perf_counter()
        if capture_at is None:
            # This probe starts on the source -92 apron. All subsequent
            # traversal up the steps uses ordinary movement input.
            yaw = math.degrees(math.atan2(dy, dx))
            if tight_view:
                x, y = x + 20 * dx, y + 20 * dy
                # Look toward the side wall while approaching each corner.
                yaw += corner_yaw
            pawn.set_actor_location(unreal.Vector(x, y, -63), False, True)
            movement.stop_movement_immediately()
            pawn.get_controller().set_control_rotation(
                unreal.Rotator(pitch=-66 if tight_view else -40, yaw=yaw)
            )
            capture_at = now + 0.75
            screenshot = None
            return
        if now < capture_at:
            return
        if screenshot is None:
            controller = pawn.get_controller()
            camera = controller.get_editor_property("player_camera_manager")
            unreal.log(f"Loop 4 L25 {name} camera at {camera.get_camera_location()} "
                       f"with {camera.get_camera_rotation()}, FOV {camera.get_fov_angle():.1f}")
            screenshot = os.path.join(os.environ["UNREALAA_L25_PROBE_OUTPUT"], f"player-{name}.png")
            unreal.SystemLibrary.execute_console_command(pawn, f'HighResShot 720x450 filename="{screenshot}"')
            return
        if not os.path.isfile(screenshot):
            if now - capture_at > 10:
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.log_error(f"Loop 4 L25 did not produce {screenshot}")
            return
        if start_time is None:
            start_time = now
            return
        position = pawn.get_actor_location()
        progress = (position.x - goal) * dx if dx else (position.y - goal) * dy
        if progress >= 0:
            if not -18 <= position.z <= -11:
                raise RuntimeError(f"L25 {name} reached unexpected height {position}")
            unreal.log(f"Loop 4 L25 walked up {name} corner to {position}")
            index += 1
            start_time = None
            capture_at = None
        elif now - start_time < 5:
            pawn.add_movement_input(unreal.Vector(dx, dy, 0), 1.0)
            return
        else:
            camera = pawn.get_component_by_class(unreal.CameraComponent)
            unreal.log_error(f"Loop 4 L25 stalled at {name} corner: {position}; camera {camera.get_world_location()}")
            unreal.unregister_slate_post_tick_callback(handle)
            return
        if index == len(corners):
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log("Loop 4 L25 stair walk complete")

    handle = unreal.register_slate_post_tick_callback(step)
    if in_pie:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()


mode = os.environ["UNREALAA_LOOP4_PROFILE"]
if mode == "edit":
    profile_surface_edits()
elif mode in ("pie", "standalone"):
    profile_walk(mode)
elif mode in ("l25-walk", "l25-pie", "l25-tight"):
    probe_stair_movement(mode == "l25-pie", tight_view=mode == "l25-tight")
else:
    raise ValueError(f"Unknown Loop 4 profile: {mode}")
