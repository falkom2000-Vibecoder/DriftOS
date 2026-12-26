# MonoSlide SP-16 v0.1
Open source acid synth from Eurikon / Twisted Cable, MonoSlide 1.0.5 revision fa35858641ebc4cd9c161e99cf4ff0fcb8979596. GPL-3.0-or-later with MIT Open303 and public-domain Ooura FFT.
Original 4x oversampled DSP retained, plus 18 sound parameters, MIDI note priority, overlapping note slide, velocity accent and CLAP state. The original theme selector and MPC GUI are not included. Fixed-size FFT work buffers replace dynamic allocations. Float audio retains full precision rather than passing through MPC's original int16 boundary.
SP-16 install: turn off SP-16, copy Plugins/MonoSlide.clap into Plugins/ at the root of DriftOS USB stick, restart, select PLUGIN track, MonoSlide. No firmware change. Start with one instance in an empty project. Real-time CPU usage has not been measured on the SP-16.
Source: Source/ and https://github.com/falkom2000-Vibecoder/DriftOS/tree/monoslide-sp16-v0.1/monoslide-port
Upstream: https://github.com/Eurikon/mpc-vst-plugins/tree/monoslide-v1.0.5/Instruments/Monoslide
Build: see build-arm.sh; supports 44.1/48 kHz. Licenses included.
