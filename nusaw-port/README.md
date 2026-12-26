# NuSaw SP-16 v0.1.0 (experimental)
An independent CLAP port of NuSaw (Charles Vestal, MIT), based on the vendored DSP of https://github.com/saustin2010/mpc-vst-nusaw.
Includes the original engine, effects, and 27 factory presets accessible via the Patch parameter; 25 sound parameters. Uses DriftOS's own parameter editor (not MPC graphics). 44.1 kHz only. Actual SP-16 CPU usage is not yet measured. 
Install: Copy NuSaw.clap to Plugins/ at the root of your DriftOS USB drive while the unit is off. Restart, select a PLUGIN track, select NuSaw. First test on an empty project and use one instance. If needed, remove the file while powered off to undo. Does not replace firmware.
Build: on native Linux use g++ -std=c++14 -O2 -fPIC -shared -fvisibility=hidden -Iinclude nusaw_clap.cpp nusaw_engine.cpp -Wl,--version-script=exports.map -o NuSaw-desktop.clap -lm. The desktop .clap is **not** compatible with the SP-16.
ARM build: see build-arm.sh and CI workflow. Requires an armel cross compiler and Debian wheezy armel libc 2.13. Run the SDK ELF checker before installing.
CLAP headers MIT license in LICENSE-CLAP. Original NuSaw license in LICENSE.
