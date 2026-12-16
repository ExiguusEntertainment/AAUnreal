# Town and pause effect clocks

The original Town form does not run the dungeon effect update. Its apparent
effect-update calls in `HARDFORM.C` are disabled test callbacks. Paused source
updates refresh the previous-time marker, so resuming does not charge the
effect owner for the paused interval.

The native player freezes timed-owner advancement in Town and while the world
is paused. A deliberately dispatched paused player tick also advances nothing;
the first resumed tick applies only its own delta. The native regression uses
an actual Town game mode, an Unreal paused world, real player ticks, and the
ordinary travel-option restoration path.

There is an intentional persistence difference: the original Town exit saves
character statistics, removing timed effects before equipment is readied again.
The port retains its established saved timed-owner contract across Town and
travel. This round does not clear those earned owners or silently change old
saves. Original fixed-point movement and future multiplayer clock authority
remain separate work.
