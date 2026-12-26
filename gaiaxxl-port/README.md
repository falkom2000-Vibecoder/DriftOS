# GAIAXXL SP-16 v0.1.0 (experimental)
Independent CLAP port of GAIAXXL v0.1.3, copyright 2026 L'Cronx (sunskiefer).
Upstream: https://github.com/sunskiefer/GAIAXXL/tree/036517bb31f910d2064568c41394ed533a3c8de4
GPL-3.0-or-later; KORG waveform data BSD-3-Clause; CLAP headers and engine interface MIT. See licenses.
Modified 2026-12-26: CLAP adapter, parameter pages, ARM build, host transport, hard reset fixes and removal of constant fuzz DC offset at zero input. The original 3-tone engine, effects, arp and 64 factory patches are retained.
Install: switch off the SP-16, copy Plugins/GAIAXXL.clap to the Plugins folder of the DriftOS stick; restart and choose PLUGIN track, GAIAXXL. First try one instance in an empty project. Use the Patch parameter to select factory sounds; all editable controls use the DriftOS generic parameter pages, not the MPC GUI. Hardware CPU usage has not been measured. If playback stutters use fewer notes/tones or disable FX. 
Source: complete corresponding source is in Source/ in this archive. Build: run gen_clap_params.py then build-arm.sh with the old Debian armel libc extracted into OLD_SYSROOT. CLAP sample rate 44.1 kHz.
