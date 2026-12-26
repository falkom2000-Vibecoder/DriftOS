#pragma once
#include <cstdint>
struct Def{const char* key;const char* name;float lo,hi,def;const char* opts[9];};
enum {P_cutoff,P_env_mod,P_decay,P_drive,P_accent,P_resonance,P_fine,P_level,P_waveform,P_slide_time,P_vcf_range,P_decay_range,P_sustain,P_release,P_blend,P_bass_comp,P_legato,P_accent_threshold,Count};
static const Def defs[]={
{"cutoff","Cutoff",0.0f,1.0f,0.5f,{}},
{"env_mod","Env Mod",0.0f,1.0f,0.5f,{}},
{"decay","Decay",0.0f,1.0f,0.5f,{}},
{"drive","Drive",0.0f,1.0f,0.75f,{}},
{"accent","Accent",0.0f,1.0f,0.5f,{}},
{"resonance","Resonance",0.0f,1.0f,0.0f,{}},
{"fine","Fine Tune",-1.0f,1.0f,0.0f,{}},
{"level","Level",0.0f,1.0f,0.75f,{}},
{"waveform","Waveform",0.0f,1.0f,0.0f,{"Saw","Square"}},
{"slide_time","Slide Time",0.0f,1.0f,0.75f,{}},
{"vcf_range","VCF Range",-1.0f,0.0f,0.0f,{}},
{"decay_range","Decay Range",-1.0f,1.0f,0.0f,{}},
{"sustain","Sustain",0.0f,1.0f,0.0f,{}},
{"release","Release",0.0f,1.0f,0.0f,{}},
{"blend","Wave Blend",0.0f,1.0f,0.0f,{}},
{"bass_comp","Bass Compensation",0.0f,1.0f,1.0f,{}},
{"legato","Legato Slide",0.0f,1.0f,1.0f,{"Off","On"}},
{"accent_threshold","Accent Velocity",1.0f,127.0f,100.0f,{}},
};
