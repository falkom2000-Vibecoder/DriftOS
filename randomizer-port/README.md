# Randomizer 0.4.1 – DriftOS SP-16 port v0.1
Original DSP: GreasyCratez Randomizer, MIT, source revision 75e130349ac01239872ce01765055daa4160d047.
https://github.com/GreasyCratez/Randomizer
Port: headless CLAP, ARMv7-A / softfp, glibc <= 2.13. No VST2 or MPC GUI dependency.
Source and build: https://github.com/falkom2000-Vibecoder/DriftOS/tree/randomizer-sp16-v0.1/randomizer-port

## Installation
1. Extract the ZIP; copy the Plugins folder (or only Randomizer.clap into the existing Plugins folder) to your DriftOS USB drive.
2. Restart/rescan DriftOS and select Randomizer as an instrument on a track.
3. Start playback (Play = Transport), or set Play = Always for a self-running idea. Hold Key and Latch can use pad/note events. If no host tempo arrives, use Tempo = Free and Free BPM.
4. Set Randomize to On to generate a new idea. It automatically returns to Ready. Style selects a genre; Mutate changes the current idea, Undo goes back, Recall Idea swaps with the previous idea.
5. The plugin uses four internal tracks A-D, 13 synthesis engines, 236 parameters and stereo output. No extra sample files or MPC presets required. State is saved by the CLAP host; randomizer undo history is session-only.

No original MPC screen; parameters use the DriftOS generic CLAP controls. Four internal tracks can be CPU-intensive; begin with one instance, disable unused tracks or reduce polyphony. ARM QEMU smoke test is not a physical SP-16 performance or UI test. The firmware and existing plugins are not changed.

Licenses: LICENSE (Randomizer), LICENSE-SDK (inMusic DSP SDK), LICENSE-CLAP (CLAP).
