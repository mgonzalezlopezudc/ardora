# Night Watch

Watch the [33-second preview](doc/night-watch.mp4) or open
[night-watch.html](night-watch.html) in a browser. On GitHub, download the
file first. The interactive replay contains all six runs and works offline.

Each scene opens at a moment worth comparing. Switch between the two runs
to hold the clock still. Select **Start** and press **Play** to follow the
whole exchange. **Guided** playback slows down around short events. Choose
**1×** to watch the simulation clock advance in real time.

| Showcase | Stop here | What changes when you switch runs |
| --- | --- | --- |
| [Last Light](pass/README.md) | Access | The ship asks for airtime in both runs. Only the earlier reading makes it onto the data channel. |
| [Blind Turn](turn/README.md) | Crossing | At 183 s the ships are 785 m apart, even when the first ship's predicted position sits almost exactly on the second. |
| [Light Curtain](beam/README.md) | Far end | The wider beam delivers six more readings overall. Only the narrow beam delivers the three at 17.5, 18.5 and 19.5 s. |

## Reproduce the replay

With a [release build](../../README.md#build-ardora), run these commands from
the ARDORA root using Python 3.11 or later.

```sh
source ./setenv
python3 showcases/nightwatch/replay.py --check
```

The check runs each configuration once in a fresh directory, compares its
recorded events with the saved traces and checks the self-contained HTML
against those traces, the player and the artwork. Remove `--check` to
regenerate the traces and replay. To rebuild after changing only
[player.html](player.html) or [player.js](player.js), use
`python3 showcases/nightwatch/replay.py --offline`. The offline check in
`make check-showcases` verifies packaging only.

Each directory contains its own `omnetpp.ini`, trace extractor and notes
about the experiment. The inputs are synthetic. Each comparison uses run 0
and seed set 0. See the [satellite](doc/pass.rst), [tracking](doc/turn.rst)
and [optical](doc/beam.rst) walkthroughs for the measurement boundaries.

The player draws on ARDORA's [device icons](../../images/ardora/detailed)
and [emblem](../../images/brand/ARDORA-emblem.svg). The three background
illustrations were generated with OpenAI image generation from the
[prompts in art](art). They provide scenery only. Tracks, timing and
outcomes come from scenario inputs and simulation records.

The silent film uses the same scene drawings and event records. Each
experiment gets 11 seconds on screen. Read the simulation clock to measure
a delay. The film pauses the harbour at 183 s and switches the beam angle
at 19.65 s to compare readings at the same range.
