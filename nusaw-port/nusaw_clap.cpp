// MIT: NuSaw original engine and factory patches by Charles Vestal.
// SP-16 CLAP adaptation, retaining original synthesis and effects.
#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/ext/tail.h>
#include <atomic>
#include <new>
#include "nusaw_plugin.cpp"

namespace {
constexpr clap_id Patch = P_COUNT;
constexpr unsigned Count = P_COUNT + 1;
const char* const features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const clap_plugin_descriptor_t descriptor = {CLAP_VERSION, "org.nusaw.sp16", "NuSaw", "Charles Vestal", "https://github.com/charlesvestal/schwung-nusaw", "", "", "0.1.0", "NuSaw supersaw for SP-16", features};
struct Instance {
    clap_plugin_t plugin{};
    const clap_host_t* host{};
    nsaw_instance_t* dsp{};
    std::atomic<float> values[Count];
    std::atomic<bool> rescan{false};
};
Instance& self(const clap_plugin_t* p) {return *static_cast<Instance*>(p->plugin_data);}
void publish(Instance& s) {
    for(unsigned i=0;i<P_COUNT;++i) s.values[i].store(s.dsp->params[i]);
    s.values[Patch].store(s.dsp->current_preset);
}
void clear_audio(Instance& s) {
    auto& d=*s.dsp;
    nsaw_engine_init(&d.engine);
    apply_params_to_engine(&d);
    auto l=d.fx.delay_buf_l, r=d.fx.delay_buf_r;
    memset(l,0,DELAY_MAX_SAMPLES*sizeof(float)); memset(r,0,DELAY_MAX_SAMPLES*sizeof(float));
    memset(&d.fx,0,sizeof(d.fx)); d.fx.delay_buf_l=l; d.fx.delay_buf_r=r;
}
void set(Instance& s, clap_id id, double value) {
    if(!isfinite(value)||id>=Count)return;
    if(id==Patch){
        int n=(int)round(fmax(0,fmin(FACTORY_PRESET_COUNT-1,value)));
        apply_preset(s.dsp,n); publish(s);
        if(!s.rescan.exchange(true))s.host->request_callback(s.host);
        return;
    }
    const auto& def=g_shadow_params[id];
    float v=(float)fmax(def.min_val,fmin(def.max_val,value));
    if(def.type==PARAM_TYPE_INT) v=roundf(v);
    if(id==P_SAW_COUNT) v=(int)v|1;
    s.dsp->params[id]=v; apply_params_to_engine(s.dsp); s.values[id].store(v);
}
void event(Instance& s,const clap_event_header_t* e) {
    if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
    auto& d=*s.dsp;
    switch(e->type){
    case CLAP_EVENT_NOTE_ON: case CLAP_EVENT_NOTE_OFF: case CLAP_EVENT_NOTE_CHOKE:{
        if(e->size<sizeof(clap_event_note_t))break;
        auto& n=*reinterpret_cast<const clap_event_note_t*>(e);
        if(e->type==CLAP_EVENT_NOTE_ON&&n.key>=0&&n.key<=127)nsaw_engine_note_on(&d.engine,n.key,(float)n.velocity);
        else if(e->type==CLAP_EVENT_NOTE_OFF){if(n.key<0)nsaw_engine_all_notes_off(&d.engine);else nsaw_engine_note_off(&d.engine,n.key);}
        else if(e->type==CLAP_EVENT_NOTE_CHOKE){if(n.key<0)clear_audio(s);else for(auto& v:d.engine.voices)if(v.note==n.key){v.active=0;v.amp_env.stage=NSAW_ENV_OFF;v.amp_env.level=0;v.filt_env.stage=NSAW_ENV_OFF;v.filt_env.level=0;}}
        break;}
    case CLAP_EVENT_MIDI:{
        if(e->size<sizeof(clap_event_midi_t))break;
        auto& m=*reinterpret_cast<const clap_event_midi_t*>(e);
        if((m.data[0]&0xf0)==0xb0&&m.data[1]==120)clear_audio(s);
        else v2_on_midi(&d,m.data,3,0);
        break;}
    case CLAP_EVENT_PARAM_VALUE:{
        if(e->size<sizeof(clap_event_param_value_t))break;
        auto& v=*reinterpret_cast<const clap_event_param_value_t*>(e);
        set(s,v.param_id,v.value);break;}
    default:break;
    }
}
const clap_plugin_params_t params={
    [](const clap_plugin_t*)->uint32_t{return Count;},
    [](const clap_plugin_t*,uint32_t index,clap_param_info_t* info){
        if(index>=Count)return false;
        // Put patch select first, then order controls for the six hardware encoders.
        static const clap_id order[]={Patch,P_SAW_COUNT,P_DETUNE,P_SPREAD,P_SUB_LEVEL,P_SUB_OCTAVE,
            P_CUTOFF,P_RESONANCE,P_F_AMOUNT,P_VOLUME,P_VEL_SENS,P_BEND_RANGE,
            P_ATTACK,P_DECAY,P_SUSTAIN,P_RELEASE,P_F_ATTACK,P_F_DECAY,
            P_F_SUSTAIN,P_F_RELEASE,P_CHORUS_MIX,P_CHORUS_DEPTH,P_DELAY_MIX,P_DELAY_TIME,
            P_DELAY_FBACK,P_DELAY_TONE};
        auto id=order[index]; *info={};info->id=id;
        if(id==Patch){info->flags=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_ENUM|CLAP_PARAM_IS_AUTOMATABLE; info->max_value=FACTORY_PRESET_COUNT-1;snprintf(info->name,sizeof info->name,"Patch");}
        else {const auto& d=g_shadow_params[id];info->flags=CLAP_PARAM_IS_AUTOMATABLE|(d.type==PARAM_TYPE_INT?CLAP_PARAM_IS_STEPPED:0);info->min_value=d.min_val;info->max_value=d.max_val;info->default_value=g_factory_presets[0].params[id];snprintf(info->name,sizeof info->name,"%s",d.name);}
        return true;
    },
    [](const clap_plugin_t* p,clap_id id,double* v){if(id>=Count)return false;*v=self(p).values[id].load();return true;},
    [](const clap_plugin_t*,clap_id id,double v,char* out,uint32_t len){
        if(id>=Count||!isfinite(v)||!len)return false;
        if(id==Patch){int n=(int)fmax(0,fmin(FACTORY_PRESET_COUNT-1,round(v)));snprintf(out,len,"%s",g_factory_presets[n].name);}
        else if(g_shadow_params[id].type==PARAM_TYPE_INT)snprintf(out,len,"%.0f",v);
        else snprintf(out,len,"%.1f %%",v*100);
        return true;
    },nullptr,
    [](const clap_plugin_t* p,const clap_input_events_t* in,const clap_output_events_t*){if(in)for(uint32_t i=0;i<in->size(in);i++)event(self(p),in->get(in,i));}
};
const clap_plugin_audio_ports_t audio={
    [](const clap_plugin_t*,bool in)->uint32_t{return in?0:1;},
    [](const clap_plugin_t*,uint32_t i,bool in,clap_audio_port_info_t* info){if(i||in)return false;*info={};info->id=0;snprintf(info->name,sizeof info->name,"Stereo");info->flags=CLAP_AUDIO_PORT_IS_MAIN;info->channel_count=2;info->port_type=CLAP_PORT_STEREO;info->in_place_pair=CLAP_INVALID_ID;return true;}
};
const clap_plugin_note_ports_t notes={
    [](const clap_plugin_t*,bool in)->uint32_t{return in?1:0;},
    [](const clap_plugin_t*,uint32_t i,bool in,clap_note_port_info_t* info){if(i||!in)return false;*info={};info->id=0;info->supported_dialects=CLAP_NOTE_DIALECT_CLAP|CLAP_NOTE_DIALECT_MIDI;info->preferred_dialect=CLAP_NOTE_DIALECT_MIDI;snprintf(info->name,sizeof info->name,"Notes");return true;}
};
bool write_all(const clap_ostream_t* st,const void* ptr,size_t n){auto c=(const char*)ptr;while(n){auto a=st->write(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
bool read_all(const clap_istream_t* st,void* ptr,size_t n){auto c=(char*)ptr;while(n){auto a=st->read(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
const clap_plugin_state_t state={
    [](const clap_plugin_t* p,const clap_ostream_t* st){uint32_t tag=0x3155534e;float v[Count];for(unsigned i=0;i<Count;i++)v[i]=self(p).values[i].load();return write_all(st,&tag,4)&&write_all(st,v,sizeof v);},
    [](const clap_plugin_t* p,const clap_istream_t* st){uint32_t tag;float v[Count];if(!read_all(st,&tag,4)||tag!=0x3155534e||!read_all(st,v,sizeof v))return false;for(auto a:v)if(!isfinite(a))return false;auto& s=self(p);set(s,Patch,v[Patch]);for(unsigned i=0;i<P_COUNT;i++)set(s,i,v[i]);return true;}
};
const clap_plugin_tail_t tail={[](const clap_plugin_t*)->uint32_t{return 44100*120;}};
void render(Instance& s,float* l,float* r,uint32_t frames) {
    while(frames){int n=frames>256?256:frames;auto& d=*s.dsp;
        nsaw_engine_render(&d.engine,l,r,n);
        process_chorus(&d.fx,l,r,n,d.params[P_CHORUS_MIX],d.params[P_CHORUS_DEPTH]);
        process_delay(&d.fx,l,r,n,d.params[P_DELAY_TIME],d.params[P_DELAY_FBACK],d.params[P_DELAY_MIX],d.params[P_DELAY_TONE]);
        for(int i=0;i<n;i++){if(fabsf(l[i])>.9f)l[i]=tanhf(l[i]);if(fabsf(r[i])>.9f)r[i]=tanhf(r[i]);}
        l+=n;r+=n;frames-=n;
    }
}
clap_process_status process(const clap_plugin_t* p,const clap_process_t* pr){
    if(!pr->audio_outputs_count||pr->audio_outputs[0].channel_count!=2||!pr->audio_outputs[0].data32)return CLAP_PROCESS_ERROR;
    auto& s=self(p);auto l=pr->audio_outputs[0].data32[0],r=pr->audio_outputs[0].data32[1];uint32_t pos=0;
    auto in=pr->in_events;
    if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(!e)continue;uint32_t at=e->time>pr->frames_count?pr->frames_count:e->time;if(at>pos){render(s,l+pos,r+pos,at-pos);pos=at;}event(s,e);}
    if(pos<pr->frames_count)render(s,l+pos,r+pos,pr->frames_count-pos);
    // Keep host processing while the original synth's voices and delay are ringing.
    return CLAP_PROCESS_TAIL;
}
const clap_plugin_t* create(const clap_plugin_factory_t*,const clap_host_t* host,const char* id){
    if(strcmp(id,descriptor.id)||!clap_version_is_compatible(host->clap_version))return nullptr;
    void* mem=calloc(1,sizeof(Instance));if(!mem)return nullptr;auto s=new(mem) Instance{};s->host=host;
    auto& p=s->plugin;p.desc=&descriptor;p.plugin_data=s;
    p.init=[](const clap_plugin_t* p){auto& s=self(p);s.dsp=(nsaw_instance_t*)v2_create_instance("",nullptr);if(!s.dsp)return false;if(!s.dsp->fx.delay_buf_l||!s.dsp->fx.delay_buf_r){v2_destroy_instance(s.dsp);s.dsp=nullptr;return false;}publish(s);return true;};
    p.destroy=[](const clap_plugin_t* p){auto& s=self(p);v2_destroy_instance(s.dsp);s.~Instance();free(&s);};
    p.activate=[](const clap_plugin_t* p,double sr,uint32_t,uint32_t){if(fabs(sr-44100)>0.1)return false;clear_audio(self(p));return true;};
    p.deactivate=[](const clap_plugin_t*){};
    p.start_processing=[](const clap_plugin_t*){return true;};
    p.stop_processing=[](const clap_plugin_t*){};
    p.reset=[](const clap_plugin_t* p){clear_audio(self(p));};
    p.process=process;
    p.get_extension=[](const clap_plugin_t*,const char* id)->const void*{if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;if(!strcmp(id,CLAP_EXT_TAIL))return &tail;return nullptr;};
    p.on_main_thread=[](const clap_plugin_t* p){auto& s=self(p);if(s.rescan.exchange(false)){auto h=(const clap_host_params_t*)s.host->get_extension(s.host,CLAP_EXT_PARAMS);if(h)h->rescan(s.host,CLAP_PARAM_RESCAN_VALUES);}};
    return &p;
}
const clap_plugin_factory_t factory={[](const clap_plugin_factory_t*)->uint32_t{return 1;},[](const clap_plugin_factory_t*,uint32_t i)->const clap_plugin_descriptor_t*{return i?nullptr:&descriptor;},create};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,[](const char*){return true;},[](){},[](const char* id)->const void*{return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?nullptr:&factory;}};
