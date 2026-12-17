# RFCs from Toot Toot Engineering

Copies of the Toot Toot Engineering RFCs that bear on giving the Verbalizer a TTDB (Toot Toot Database) and learning. They are here so that the assessment, [docs/ttdb-and-learning.md](../docs/ttdb-and-learning.md), and any later work can cite them beside the code.

- **Source:** [antfriend/toot-toot-engineering](https://github.com/antfriend/toot-toot-engineering/tree/a508fd6/RFCs), commit `a508fd6` (2026-11-29). The website's copy (`antfriend.github.io/RFCs`) syncs from there.
- **The files are unchanged.** That repository is the master. Do not edit them here: to update, copy them again from a newer commit and change the commit above.
- **Licence:** as in the source. [LICENSE](LICENSE) is that repository's MIT licence (Antfriend Toot Toot Engineering). Files whose footer says *License: CC0* are CC0.

## What is here, and why

| RFC | What it is | Why it is here |
|---|---|---|
| [TTDB-RFC-0001](TTDB-RFC-0001-File-Format.md) | File format: `mmpdb` block, cursor, `@LATxLONy` records | The format itself |
| [TTDB-RFC-0002](TTDB-RFC-0002-Cursor-Semantics.md) | Cursor and primitive queries | Part of the format; the queries are what a small device would answer |
| [TTDB-RFC-0003](TTDB-RFC-0003-Typed-Edges.md) | Typed edges | How records cite each other (`derived_from>`, `revises>`) |
| [TTDB-RFC-0004](TTDB-RFC-0004-Event-ID-and-Collision.md) | Record IDs and collisions | Part of the format |
| [TTDB-RFC-0005](TTDB-RFC-0005-Epistemic-Weight.md) | Epistemic weight, the `[ew]` block: `conf`, `rev`, `sal`, `touched` | How settled a record is; the base of every learning RFC below |
| [TTDB-RFC-0006](TTDB-RFC-0006-Experiential-Perception-as-Synthetic-Model.md) | Experiential perception (the Locus framework) | Required by 0007 and 0011 |
| [TTDB-RFC-0007](TTDB-RFC-0007-Locus-Point-and-Dream-Cycle.md) | Dream Cycle: episodes consolidated into beliefs while idle | Learning by consolidation |
| [TTDB-RFC-0010](TTDB-RFC-0010-Stigmergic-Fields-and-Record-Identity.md) | EVIDENCE, FIELD and PROVENANCE lanes; traces that are reinforced by use and decay | Learning by reinforcement, and the rules that keep it from rewriting what was played |
| [TTDB-RFC-0011](TTDB-RFC-0011-Precision-Weighting-and-the-Ignition-Filter.md) | Precision-weighted updates and the ignition filter | Learning how far to trust each input |
| [A32-RFC-0001](A32-RFC-0001-Architecture.md) | A TTDB as the knowledge base of a microcontroller | The nearest precedent for a TTDB on the FM-1 |
| [A32-RFC-0002](A32-RFC-0002-TTDB-Storage.md) | Storage, streaming parser and memory budget on ESP32 | What a TTDB reader needs on a small device |
| [A32-RFC-0002 Amendment A](A32-RFC-0002-Amendment-A-TBEW.md) | Parsing and writing `[ew]` blocks on ESP32 | The same, for epistemic weight |
| [A32-RFC-0003](A32-RFC-0003-Agent-Loop.md) | Sense, reason, act | The loop such a device runs |
| [TTN-RFC-0002](TTN-RFC-0002-Typed-Edges.md) | Edge type taxonomy | The edge names 0003 asks records to use |
| [TTN-RFC-0010](TTN-RFC-0010-Fleet-Pulse.md) | Fleet Pulse: a shared beat with parts, melodies and swing | The robot_team band's time base, which the arranger could follow over MIDI |

## Left in the source

Not copied, because they do not bear on this instrument:

- TTDB-RFC-0008 and 0009 (narrative metamorphosis and counter-story)
- the other TTN RFCs (mesh, radio, time sync and positioning), including TTN-RFC-0010's own dependencies 0001, 0007 and 0008: the Verbalizer would join the band over MIDI, not the radio
- TTCP (the website's renderer and globe)
- TTG (the grammar in the store). [TTG-RFC-0007](https://github.com/antfriend/toot-toot-engineering/blob/a508fd6/RFCs/TTG-RFC-0007-Acts-and-Scenes.md)'s `device` actuators are mentioned in the assessment.
- ARC-RFC-0001 and A32-RFC-0004 (a competition agent, and Claude Code setup for ESP32)

Two links in TTDB-RFC-0006, to `../feelings_ttdb.md`, point at a file that is in the source repository and not here.
