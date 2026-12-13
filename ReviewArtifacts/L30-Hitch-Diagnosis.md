# L30 first-movement hitch

The two rendered PIE runs and their standalone comparison used the same movement route. The Editor peaks were 498.7 ms and 255.7 ms between movement samples. Standalone peaked at 43.7 ms and 63.7 ms during movement. All four runs completed. [Baseline and route](Loop4-Completion/README.md#l30-movement-and-prior-collision-checks)

Timing data from Unreal Insights was aligned to the first `AddMovementInput` call in each PIE trace. The startup intervals spanned more than one engine frame. The movement call itself took about 60 microseconds in the first run and 7 microseconds in the repeat.

| Trace | Time relative to trace start | What was happening |
| --- | --- | --- |
| First PIE | 108.479–108.977 s | The Content Browser processed an item-data update for 73.9 ms. The next frame spent 74.4 ms in the Mass Entity Editor subsystem, 39.7 ms in Slate platform/input, 31.2 ms in world tick, and 21.7 ms handling async shader results. On the render thread, transient resource allocation took 62.6 ms and a Lumen scene lighting scope took 26.7 ms. |
| Repeat PIE | 13.002–13.258 s | The Content Browser processed item updates for 24.4 ms. In the next frame, Slate waited 157.8 ms in `FlushRenderingCommands`. Render-thread work included mesh draw-command caching, GPU scene upload, transient resource allocation, and the first Lumen scene lighting passes. |
| Repeat standalone | 9.774–9.890 s | A 115.8 ms startup frame occurred before the measured movement route. It included streaming, the first viewport draw, and async shader results. It had no comparable Slate render flush. |

The narrower diagnosis is Editor startup work overlapping creation of the playable render scene. The two PIE captures implicate different pieces of that startup interval. Neither capture identifies a NavMesh rebuild as the dominant cost. Lumen appears among the render work, and these exports do not establish that removing Lumen would fix the stall. Runtime rendering settings are untouched.

Raw local traces are `Saved/Loop4Finish-pie-1.utrace`, `Saved/Loop4Followup-pie.utrace`, and `Saved/Loop4Followup-standalone.utrace`. The corresponding filtered timing exports are in `Saved/Loop4Insights/`.
