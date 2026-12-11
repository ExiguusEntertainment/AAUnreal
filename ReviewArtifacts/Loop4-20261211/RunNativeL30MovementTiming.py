import math
import time
import unreal

PATH = [(2044, 988), (2320, 1292), (2660, 1516), (2320, 1292), (2044, 988), (1608, 432)] * 2
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
requested = time.perf_counter()
previous_time = None
previous_position = None
last_motion = None
frames = []
point = 0

def walk(delta_time):
    global previous_time, previous_position, last_motion, point
    now = time.perf_counter()
    world = editor.get_game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0) if world else None
    if pawn is None:
        return
    position = pawn.get_actor_location()
    if previous_time is None:
        unreal.log(f'L30 timing start {now - requested:.3f} seconds at ({position.x:.1f}, {position.y:.1f})')
        last_motion = now
    elif abs(position.x - previous_position.x) + abs(position.y - previous_position.y) > 0.05:
        interval = 1000 * (now - previous_time)
        frames.append(interval)
        last_motion = now
        if interval > 100:
            unreal.log(f'L30 timing hitch {interval:.1f} ms at ({position.x:.1f}, {position.y:.1f})')
    previous_time, previous_position = now, position
    x, y = PATH[point]
    dx, dy = x - position.x, y - position.y
    distance = math.hypot(dx, dy)
    if distance < 12:
        point += 1
        if point == len(PATH):
            unreal.unregister_slate_post_tick_callback(tick)
            unreal.log(f'L30 timing walk complete with {len(frames)} moving frames, max {max(frames):.1f} ms, {sum(f > 100 for f in frames)} over 100 ms')
        return
    if now - last_motion > 3:
        unreal.unregister_slate_post_tick_callback(tick)
        unreal.log(f'L30 timing walk stalled at point {point} and ({position.x:.1f}, {position.y:.1f}, {position.z:.1f}) toward ({x}, {y})')
        return
    pawn.add_movement_input(unreal.Vector(dx / distance, dy / distance, 0), 1.0)

tick = unreal.register_slate_post_tick_callback(walk)
level_editor.editor_request_begin_play()
