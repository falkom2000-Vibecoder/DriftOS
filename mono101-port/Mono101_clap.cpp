// AGPL-3.0-only: SP-16 adapter for Mono-101, using the original Lemus circuit engine.
#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include "src/params.h"
#include "src/onex1/engine.h"
#include "src/onex1/presets_factory.h"
namespace {
const char*const features[]={CLAP_PLUGIN_FEATURE_INSTRUMENT,CLAP_PLUGIN_FEATURE_SYNTHESIZER,CLAP_PLUGIN_FEATURE_MONO,nullptr};
const clap_plugin_descriptor_t descriptor={CLAP_VERSION,"org.sd88me.mono101.sp16","Mono-101","sd88me","https://github.com/sd88me/mpc-vst-mono101","","","0.1.0-sp16","Lemus circuit-modelled mono synthesizer",features};
constexpr double LfoScale[]={.25,1,15}, Div[]={.25,1./3,.5,2./3,1,2,4,8,16};
struct Port {
 clap_plugin_t p{};const clap_host_t* host{};std::atomic<float> vals[Count];std::atomic<bool> changed{false};
 onex1::Engine engines[3];onex1::Event ev[256]{};int queued=0,quality=-1;bool active=false,playing=false,tempo=false,beats=false;double sr=44100,bpm=120,ppq=0;
 Port(){for(int i=0;i<P_COUNT;i++)vals[i].store(defs[i].def);vals[P_PATCH].store(0);}
 float get(int i)const{return vals[i].load(std::memory_order_relaxed);}
 int getInt(int i)const{return int(get(i));}
 #include "src/controls.inc"
};
Port& self(const clap_plugin_t* p){return *static_cast<Port*>(p->plugin_data);}
void notify(Port& s){if(!s.changed.exchange(true)&&s.host->request_callback)s.host->request_callback(s.host);}
void value(Port& s,int i,float v){auto& d=defs[i];v=std::clamp(v,d.lo,d.hi);s.vals[i].store(d.opts[0]?roundf(v):v,std::memory_order_relaxed);}
void patch(Port& s,int k){for(int i=0;i<P_COUNT;i++)if(i!=P_quality)value(s,i,defs[i].def);
 if(k){const char* v=onex1::kFactoryPresets[k-1].values;while(*v){const char* eq=strchr(v,'=');if(!eq)break;char* end;float a=strtof(eq+1,&end);for(int i=0;i<P_COUNT;i++)if(strlen(defs[i].key)==size_t(eq-v)&&!strncmp(defs[i].key,v,eq-v)){value(s,i,a);break;}if(end==eq+1)break;v=end;while(*v==' ')++v;}}
 s.vals[P_PATCH].store(k);notify(s);}
void set(Port& s,clap_id id,double v){if(id>=Count||!std::isfinite(v))return;if(id==P_PATCH)patch(s,int(std::clamp(round(v),0.,double(onex1::kNumFactoryPresets))));else value(s,id,float(v));}
void reset(Port& s){s.queued=0;if(s.active)for(auto& e:s.engines)e.hardReset();}
void push(Port& s,unsigned a,unsigned b,unsigned c){if(s.queued==256){reset(s);return;}auto& e=s.ev[s.queued++];e.frame=0;e.b[0]=a;e.b[1]=b;e.b[2]=c;}
void transport(Port& s,const clap_event_transport_t* t){if(!t){s.playing=s.beats=s.tempo=false;return;}s.playing=t->flags&CLAP_TRANSPORT_IS_PLAYING;s.beats=t->flags&CLAP_TRANSPORT_HAS_BEATS_TIMELINE;s.tempo=(t->flags&CLAP_TRANSPORT_HAS_TEMPO)&&std::isfinite(t->tempo)&&t->tempo>0;if(s.tempo)s.bpm=t->tempo;if(s.beats)s.ppq=double(t->song_pos_beats)/CLAP_BEATTIME_FACTOR;}
void event(Port& s,const clap_event_header_t* e){if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
 switch(e->type){
 case CLAP_EVENT_NOTE_ON:case CLAP_EVENT_NOTE_OFF:case CLAP_EVENT_NOTE_CHOKE:{if(e->size<sizeof(clap_event_note_t))break;auto n=(const clap_event_note_t*)e;if(e->type==CLAP_EVENT_NOTE_CHOKE){reset(s);break;}if(n->key<0){if(e->type==CLAP_EVENT_NOTE_OFF)push(s,0xb0,123,0);break;}if(n->key>127)break;push(s,e->type==CLAP_EVENT_NOTE_ON?0x90:0x80,n->key,e->type==CLAP_EVENT_NOTE_ON?std::max(1,int(round(std::clamp(n->velocity,0.,1.)*127))):0);break;}
 case CLAP_EVENT_MIDI:{if(e->size<sizeof(clap_event_midi_t))break;auto m=(const clap_event_midi_t*)e;if((m->data[0]&0xf0)==0xb0&&m->data[1]==120)reset(s);else push(s,m->data[0],m->data[1]&127,m->data[2]&127);break;}
 case CLAP_EVENT_PARAM_VALUE:{if(e->size<sizeof(clap_event_param_value_t))break;auto v=(const clap_event_param_value_t*)e;set(s,v->param_id,v->value);break;}
 case CLAP_EVENT_TRANSPORT:if(e->size>=sizeof(clap_event_transport_t))transport(s,(const clap_event_transport_t*)e);break;
 }}
static const clap_id first[]={P_PATCH,P_vcf_freq,P_vcf_res,P_vcf_env,P_decay,P_volume,P_quality};
int indexToId(int i){if(i<int(sizeof(first)/sizeof(*first)))return first[i];int n=sizeof(first)/sizeof(*first);for(int a=0;a<Count;a++){bool skip=false;for(auto b:first)if(a==int(b))skip=true;if(!skip&&n++==i)return a;}return -1;}
const clap_plugin_params_t params={
 [](const clap_plugin_t*)->uint32_t{return Count;},
 [](const clap_plugin_t*,uint32_t i,clap_param_info_t* p){int id=indexToId(i);if(id<0)return false;*p={};p->id=id;p->flags=CLAP_PARAM_IS_AUTOMATABLE;if(id==P_PATCH){p->flags|=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_ENUM;p->max_value=onex1::kNumFactoryPresets;snprintf(p->name,sizeof p->name,"Patch");}else{auto& d=defs[id];p->min_value=d.lo;p->max_value=d.hi;p->default_value=d.def;if(d.opts[0])p->flags|=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_ENUM;snprintf(p->name,sizeof p->name,"%s",d.name);}return true;},
 [](const clap_plugin_t* p,clap_id id,double* v){if(id>=Count)return false;*v=self(p).get(id);return true;},
 [](const clap_plugin_t*,clap_id id,double v,char* out,uint32_t len){if(id>=Count||!len||!std::isfinite(v))return false;if(id==P_PATCH){int n=std::clamp(int(round(v)),0,onex1::kNumFactoryPresets);snprintf(out,len,"%s",n?onex1::kFactoryPresets[n-1].name:"Init");}else{auto& d=defs[id];v=std::clamp(v,double(d.lo),double(d.hi));if(d.opts[0])snprintf(out,len,"%s",d.opts[int(round(v))]);else snprintf(out,len,"%.1f",v);}return true;},nullptr,
 [](const clap_plugin_t* p,const clap_input_events_t* in,const clap_output_events_t*){if(in)for(uint32_t i=0;i<in->size(in);i++)event(self(p),in->get(in,i));}
};
const clap_plugin_audio_ports_t audio={
 [](const clap_plugin_t*,bool in)->uint32_t{return in?0:1;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_audio_port_info_t* p){if(i||in)return false;*p={};p->id=0;p->channel_count=2;p->flags=CLAP_AUDIO_PORT_IS_MAIN;p->port_type=CLAP_PORT_STEREO;p->in_place_pair=CLAP_INVALID_ID;snprintf(p->name,sizeof p->name,"Stereo");return true;}
};
const clap_plugin_note_ports_t notes={
 [](const clap_plugin_t*,bool in)->uint32_t{return in?1:0;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_note_port_info_t* p){if(i||!in)return false;*p={};p->id=0;p->supported_dialects=CLAP_NOTE_DIALECT_MIDI|CLAP_NOTE_DIALECT_CLAP;p->preferred_dialect=CLAP_NOTE_DIALECT_MIDI;snprintf(p->name,sizeof p->name,"Notes");return true;}
};
bool wr(const clap_ostream_t* st,const void* ptr,size_t n){auto c=(const char*)ptr;while(n){auto a=st->write(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
bool rd(const clap_istream_t* st,void* ptr,size_t n){auto c=(char*)ptr;while(n){auto a=st->read(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
const clap_plugin_state_t state={
 [](const clap_plugin_t* p,const clap_ostream_t* st){uint32_t h[2]={0x3130314d,Count};float a[Count];for(int i=0;i<Count;i++)a[i]=self(p).get(i);return wr(st,h,sizeof h)&&wr(st,a,sizeof a);},
 [](const clap_plugin_t* p,const clap_istream_t* st){uint32_t h[2];float a[Count];if(!rd(st,h,sizeof h)||h[0]!=0x3130314d||h[1]!=Count||!rd(st,a,sizeof a))return false;for(auto v:a)if(!std::isfinite(v))return false;auto& s=self(p);for(int i=0;i<P_COUNT;i++)value(s,i,a[i]);s.vals[P_PATCH].store(std::clamp(roundf(a[P_PATCH]),0.f,float(onex1::kNumFactoryPresets)));reset(s);notify(s);return true;}
};
int wanted(Port& s){int q=s.getInt(P_quality);return q==0?0:q==2?1:2;}
void render(Port& s,float* l,float* r,uint32_t n){while(n){int count=std::min(n,64u),q=wanted(s);if(q!=s.quality){if(s.quality>=0)s.engines[s.quality].hardReset();s.quality=q;}auto& e=s.engines[q];e.setControls(s.controls());e.range=sh101::Range(s.getInt(P_range));e.transpose=sh101::Transpose(s.getInt(P_transpose));e.setSync(s.getInt(P_mods)&&s.getInt(P_lfo_sync)&&s.tempo?Div[s.getInt(P_lfo_div)]:0,s.bpm,s.playing&&s.beats,s.ppq,s.sr);e.render(l,count,s.ev,s.queued);s.queued=0;for(int i=0;i<count;i++){float v=l[i];if(!std::isfinite(v))v=0;v=std::clamp(v,-1.f,1.f);r[i]=l[i]=v;}if(s.playing&&s.beats)s.ppq+=count*s.bpm/(60*s.sr);l+=count;r+=count;n-=count;}}
clap_process_status process(const clap_plugin_t* p,const clap_process_t* pr){auto& s=self(p);if(!s.active||!pr->audio_outputs_count||pr->audio_outputs[0].channel_count!=2||!pr->audio_outputs[0].data32)return CLAP_PROCESS_ERROR;auto l=pr->audio_outputs[0].data32[0],r=pr->audio_outputs[0].data32[1];transport(s,pr->transport);uint32_t pos=0;auto in=pr->in_events;
#if defined(__arm__)
 unsigned fp;asm volatile("vmrs %0, fpscr":"=r"(fp));unsigned fz=fp|(1u<<24);asm volatile("vmsr fpscr, %0"::"r"(fz));
#endif
 if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(!e)continue;auto at=std::min(e->time,pr->frames_count);if(at>pos){render(s,l+pos,r+pos,at-pos);pos=at;}event(s,e);}if(pos<pr->frames_count)render(s,l+pos,r+pos,pr->frames_count-pos);
#if defined(__arm__)
 asm volatile("vmsr fpscr, %0"::"r"(fp));
#endif
 return CLAP_PROCESS_CONTINUE;}
const clap_plugin_t* create(const clap_plugin_factory_t*,const clap_host_t* h,const char* id){if(strcmp(id,descriptor.id)||!clap_version_is_compatible(h->clap_version))return nullptr;void* m=calloc(1,sizeof(Port));if(!m)return nullptr;auto s=new(m) Port{};s->host=h;auto& p=s->p;p.desc=&descriptor;p.plugin_data=s;p.init=[](const clap_plugin_t* p){for(auto& e:self(p).engines)if(!e.ready())return false;return true;};p.destroy=[](const clap_plugin_t* p){auto& s=self(p);s.~Port();free(&s);};
 p.activate=[](const clap_plugin_t* p,double sr,uint32_t,uint32_t){auto& s=self(p);if(sr!=44100&&sr!=48000)return false;s.sr=sr;for(int i=0;i<3;i++){auto& e=s.engines[i];e.eco=i==1;e.low=i==2;e.setControls(s.controls());e.prepare(sr,64);}s.active=true;s.quality=-1;return true;};p.deactivate=[](const clap_plugin_t* p){self(p).active=false;};p.start_processing=[](const clap_plugin_t* p){return self(p).active;};p.stop_processing=[](const clap_plugin_t*){};p.reset=[](const clap_plugin_t* p){reset(self(p));};p.process=process;
 p.get_extension=[](const clap_plugin_t*,const char* id)->const void*{if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;return nullptr;};p.on_main_thread=[](const clap_plugin_t* p){auto& s=self(p);if(s.changed.exchange(false)&&s.host->get_extension){auto h=(const clap_host_params_t*)s.host->get_extension(s.host,CLAP_EXT_PARAMS);if(h)h->rescan(s.host,CLAP_PARAM_RESCAN_VALUES);}};return &p;}
const clap_plugin_factory_t factory={[](const clap_plugin_factory_t*)->uint32_t{return 1;},[](const clap_plugin_factory_t*,uint32_t i)->const clap_plugin_descriptor_t*{return i?nullptr:&descriptor;},create};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,[](const char*){return true;},[](){},[](const char* id)->const void*{return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?nullptr:&factory;}};
