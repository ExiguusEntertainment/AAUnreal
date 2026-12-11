import statistics
import time
import unreal

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = [actor for actor in actors.get_all_level_actors() if actor.get_class().get_name() == 'NativeWadLevel']
if len(levels) != 1:
    unreal.log(f'WAD selection measurement complete: found {len(levels)} NativeWadLevel actors')
else:
    level = levels[0]
    count = len(level.get_components_by_class(unreal.StaticMeshComponent))
    selected = []
    next_at = 0
    frame_count = 0

    def sample(delta_time):
        global frame_count, next_at
        if time.perf_counter() < next_at:
            return
        frame_count += 1
        start = time.perf_counter()
        actors.set_selected_level_actors([level] if frame_count % 2 else [])
        duration = 1000 * (time.perf_counter() - start)
        if frame_count % 2:
            selected.append(duration)
            unreal.log(f'WAD selection sample {len(selected)}: {duration:.2f} ms')
        if len(selected) == 5:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.log(f'WAD selection measurement complete: {count} mesh components, first {selected[0]:.2f} ms, repeat median {statistics.median(selected[1:]):.2f} ms')
        next_at = time.perf_counter() + 0.25

    handle = unreal.register_slate_post_tick_callback(sample)
