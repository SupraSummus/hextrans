# Fuzz corpora

Each harness in `src/fuzz/` has two corpora.
The one in git, `src/fuzz/corpus/<harness>/`, and the seeds
are a regression-and-wiring gate,
not a coverage corpus.
The one a mutation campaign grows lives outside the repo,
in an artifact of the night that grew it.
This file says what goes in each and how a campaign's finding
becomes a commit.
Each harness documents itself in its file header,
and `tools/fuzz.sh` says where its committed inputs are,
what writes its seeds
and whether it stands up the engine.

## The loop

`tools/fuzz.sh` builds a harness with AFL++ and runs it,
the same way here and in CI:

```sh
tools/fuzz.sh replay savegame            # each committed input once
tools/fuzz.sh campaign rotation 600      # ten minutes of mutation
tools/fuzz.sh minimize rotation CRASH src/fuzz/corpus/rotation/NAME
```

Every harness, in every mode, runs one input per process,
forked after the harness has stood up.
An input that crashes in a campaign crashes in a replay,
in the same build with the same sanitizers.

A replay is what CI runs on every push for every harness
(the `replay-fuzz-corpora` job in `run-tests.yml`).
A campaign is what the night runs for the harnesses in the matrix of
`.github/workflows/fuzz-campaign.yml`.
It grows `fuzz-corpus/<harness>/`,
leaves a finding in `fuzz-crashes/<harness>/` and fails,
and ends on one line with the corpus before and after and the findings.
Locally it picks up the corpus the last campaign left;
to start from the night's, unpack the night's `fuzz-corpus-<harness>` artifact there.

A finding becomes a minimized reproducer, committed with its fix (below).
`minimize` keeps any crash,
so the reproducer's stack is worth a look before it is named.

## Seeds

Well-formed inputs that prove on every push
that the harness still builds, stands up and dispatches
(a build or wiring regression fails the replay with no bug present),
and give a campaign a starting point past the header parse.
They pin no defect.
Each comes from a source in the repo, which says what its bytes mean,
and `tools/fuzz.sh` writes them from it into `build-fuzz/seeds/<harness>/`
before each replay or campaign:

- of `fuzz_nettool` and `fuzz_command_preauth`:
  `src/fuzz/gen_smoke_seeds.py`, one per command or dispatch arm,
  spelled out and commented;
- of `fuzz_rotation` and `fuzz_command`: the scenes of `-rotationcheck`,
  which the harness writes with pak64 loaded (`write_scene_seeds`),
  and for `fuzz_command` one more that buys vehicles in a depot.

A seed is never committed,
so a new scene or command seeds the next run with no second step,
and no copy can fall behind its source.
`fuzz_pak` and `fuzz_savegame` have no seed source.
`pak/` starts its campaign from the reproducers alone
(`TODO.md`, "fuzz_pak has no seed source");
`savegame/` from the saves below.

## What is committed

**Saves**: `savegame/ai_soak.sve` and the `tests/*.sve` fixtures,
worlds the game saved ("Savegames" below).
`ai_soak.sve` is saved again by hand.

**Minimized reproducers**,
named after the bug (`oom_image_len`, `remover_type_out_of_range`, …).
One file per fixed bug, committed in the commit that fixes the bug.
Each pins one defect, so the replay fails if it comes back;
the git log of the file points at its fix.
A reproducer of `fuzz_rotation` or `fuzz_command`
names its tools by id and spells their parameters:
a number that is no tool id counts through the tools of the pakset,
and picks another one when the pakset or the engine adds a tool.
An order to a depot in `fuzz_command` counts the same way
through the vehicles on sale.

Nothing else is committed.
A file earns its place by pinning a regression
or by being a world the game saved,
not by adding a coverage edge.
A harness may replay another's reproducers:
`fuzz_command` plays those of `rotation/`,
which decode to the same actions there.

## The campaign corpus

Mutation grows a working corpus of thousands of inputs.
It stays out of the repo:
it churns on every campaign, its files are opaque,
and it adds no regression value the reproducers don't already give.
This matches libFuzzer and OSS-Fuzz practice,
where the coverage corpus lives in storage beside the source.

A campaign reads the seeds and the corpus,
and `afl-cmin` then cuts the corpus and what the campaign queued
back to the fewest inputs that keep their coverage.
So the corpus holds what the seeds miss, never a copy of a seed,
and means something only beside them:
a seed regenerated with other bytes takes what it covered out of the next start,
and the campaign has to find that again.

The night unpacks the newest corpus artifact of a run on `main`
and uploads what it grew as an artifact of its own,
kept 30 days.
A run on another branch starts from `main`'s corpus too,
but the nights after it do not read what it grew.
Not the Actions cache:
CI's ccache fills it within a day,
and it evicted each night's corpus before the next night read it.
Once every artifact has expired,
the campaign starts again from the seeds,
so nothing the repo depends on lives there.

A finding fails the night's job,
and GitHub mails whoever last changed the workflow's schedule.
A harness with findings in `TODO.md` stays red each night until they are fixed,
as CI stays red during the port (`AGENTS.md`).
The campaign goes on past a finding,
so the run's artifacts hold every crashing input of the night.
Each job's summary is the last line of `tools/fuzz.sh`,
so a night that added no coverage reads at a glance.

## When a campaign finds something

*A crash, leak, or sanitizer hit* → fix the bug, then commit one
minimized reproducer named after it alongside the fix.
Replay it once with the fix taken out:
a file that passes there pins nothing.
This is the only path by which a fuzzed input enters the corpus.

*A whole command or code path the seeds never reach* (a structural
gap, not a single interesting input) → close it in a seed source
(`gen_smoke_seeds.py`, a scene of `-rotationcheck`),
not as a committed mutated blob.
The transposed-id fix that revived the dead `nwc_tool_t`
seeds is the worked example: the gap was in the generator, so the fix
was in the generator.

*A single coverage-distinct input that is neither a bug nor a structural gap*
→ do not commit it.
It does not pin a behaviour,
so in the replay it is only one more file to run
for a coverage delta the next engine change may erase.
The campaign corpus keeps it.

## Leak detection

The three harnesses that stand up no engine run under `detect_leaks=1`,
and each frees what an input allocated,
so a leak is a real regression
(`fuzz_pak` tears down the descriptor DAG,
`fuzz_command_preauth` resets `socket_list_t`).
A fatal there throws rather than ending the process,
so the leak check at exit runs on a rejected input too.
The harnesses that stand up the engine run with `detect_leaks=0`:
the standup leaves allocations LeakSanitizer reports at exit,
and a fatal ends the process before it gets there.

## Savegames

`savegame/` holds save files,
which `fuzz_savegame` reads the way the game does.
The seed `ai_soak.sve` is a 32×32 world
with cities, industry and both AIs' lines and convoys,
saved by `-ai_soak 32 1 -until 1931.3` (see `tools/ai_soak.py`);
CI also replays the `tests/*.sve` fixtures.
A campaign unpacks them,
since mutated gzip bytes rarely get past the decompressor,
so its corpus and findings are unpacked saves, which the loader reads as well.
A save loads in well under a second;
one that runs into the timeout asks for a huge map.
