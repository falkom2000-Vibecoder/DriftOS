// GPL-3.0-or-later: SP-16 CLAP adaptation of Eurikon/Twisted Cable MonoSlide, retaining original DSP.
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
#include "src/dsp/SynthDSP.hpp"
namespace {
const char*const features[]={CLAP_PLUGIN_FEATURE_INSTRUMENT,CLAP_PLUGIN_FEATURE_SYNTHESIZER,CLAP_PLUGIN_FEATURE_MONO,nullptr};
const clap_plugin_descriptor_t descriptor={CLAP_VERSION,"org.eurikon.monoslide.sp16","MonoSlide","Twisted Cable","https://github.com/Eurikon/mpc-vst-plugins","","","0.1.0-sp16","MonoSlide acid bass synthesizer",features};
struct Port{
 clap_plugin_t p{};const clap_host_t* host{};std::atomic<float> vals[Count];std::atomic<bool> changed{false};
 SynthVoice voice; uint64_t held[16][128]{}; uint8_t velocity[16][128]{};uint64_t order=0;int note=60,channel=0;bool gate=false,slide=false,active=false;
 Port(){for(int i=0;i<Count;i++)vals[i].store(defs[i].def);}
 float get(int i)const{return vals[i].load(std::memory_order_relaxed);}
};
Port& self(const clap_plugin_t* p){return *static_cast<Port*>(p->plugin_data);}
void notify(Port& s){if(!s.changed.exchange(true)&&s.host->request_callback)s.host->request_callback(s.host);}
void value(Port& s,int i,float v){auto& d=defs[i];v=std::clamp(v,d.lo,d.hi);s.vals[i].store(d.opts[0]||i==P_accent_threshold?roundf(v):v,std::memory_order_relaxed);}
void set(Port& s,clap_id id,double v){if(id>=Count||!std::isfinite(v))return;value(s,id,float(v));if(id==P_waveform){value(s,P_blend,s.get(id));notify(s);}}
void reset(Port& s){memset(s.held,0,sizeof s.held);memset(s.velocity,0,sizeof s.velocity);s.gate=s.slide=false;s.order=0;s.note=60;s.channel=0;s.voice.reset();}
void selectNote(Port& s){uint64_t newest=0;for(int c=0;c<16;c++)for(int n=0;n<128;n++)if(s.held[c][n]>newest){newest=s.held[c][n];s.note=n;s.channel=c;}s.gate=newest!=0;if(!s.gate)s.slide=false;}
void push(Port& s,unsigned a,unsigned b,unsigned c){int type=a&0xf0,ch=a&15,n=b;if(type==0x90&&c){s.slide=s.gate&&s.get(P_legato)>.5f;if(!s.slide)s.voice.prevGate=false;s.held[ch][n]=++s.order;s.velocity[ch][n]=c;s.note=n;s.channel=ch;s.gate=true;}else if(type==0x80||type==0x90){s.held[ch][n]=0;selectNote(s);}else if(type==0xb0&&(b==120||b==123)){memset(s.held[ch],0,sizeof s.held[ch]);selectNote(s);if(b==120&&!s.gate)s.voice.reset();}}
void transport(Port&,const clap_event_transport_t*){}
void event(Port& s,const clap_event_header_t* e){if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
 switch(e->type){
 case CLAP_EVENT_NOTE_ON:case CLAP_EVENT_NOTE_OFF:case CLAP_EVENT_NOTE_CHOKE:{if(e->size<sizeof(clap_event_note_t))break;auto n=(const clap_event_note_t*)e;if(e->type==CLAP_EVENT_NOTE_CHOKE){reset(s);break;}if(n->key<0){if(e->type==CLAP_EVENT_NOTE_OFF){memset(s.held,0,sizeof s.held);selectNote(s);}break;}if(n->key>127)break;push(s,(e->type==CLAP_EVENT_NOTE_ON?0x90:0x80)|(n->channel>=0?(n->channel&15):0),n->key,e->type==CLAP_EVENT_NOTE_ON?std::max(1,int(round(std::clamp(n->velocity,0.,1.)*127))):0);break;}
 case CLAP_EVENT_MIDI:{if(e->size<sizeof(clap_event_midi_t))break;auto m=(const clap_event_midi_t*)e;if((m->data[0]&0xf0)==0xb0&&m->data[1]==120)reset(s);else push(s,m->data[0],m->data[1]&127,m->data[2]&127);break;}
 case CLAP_EVENT_PARAM_VALUE:{if(e->size<sizeof(clap_event_param_value_t))break;auto v=(const clap_event_param_value_t*)e;set(s,v->param_id,v->value);break;}
 case CLAP_EVENT_TRANSPORT:if(e->size>=sizeof(clap_event_transport_t))transport(s,(const clap_event_transport_t*)e);break;
 }}
const clap_plugin_params_t params={
 [](const clap_plugin_t*)->uint32_t{return Count;},
 [](const clap_plugin_t*,uint32_t i,clap_param_info_t* p){if(i>=Count)return false;*p={};p->id=i;auto& d=defs[i];p->flags=CLAP_PARAM_IS_AUTOMATABLE;p->min_value=d.lo;p->max_value=d.hi;p->default_value=d.def;if(d.opts[0])p->flags|=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_ENUM;else if(i==P_accent_threshold)p->flags|=CLAP_PARAM_IS_STEPPED;snprintf(p->name,sizeof p->name,"%s",d.name);return true;},
 [](const clap_plugin_t* p,clap_id id,double* v){if(id>=Count)return false;*v=self(p).get(id);return true;},
 [](const clap_plugin_t*,clap_id id,double v,char* out,uint32_t len){if(id>=Count||!len||!std::isfinite(v))return false;auto& d=defs[id];v=std::clamp(v,double(d.lo),double(d.hi));if(d.opts[0])snprintf(out,len,"%s",d.opts[int(round(v))]);else snprintf(out,len,id==P_accent_threshold?"%.0f":"%.2f",v);return true;},nullptr,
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
 [](const clap_plugin_t* p,const clap_ostream_t* st){uint32_t h[2]={0x3144534d,Count};float a[Count];for(int i=0;i<Count;i++)a[i]=self(p).get(i);return wr(st,h,sizeof h)&&wr(st,a,sizeof a);},
 [](const clap_plugin_t* p,const clap_istream_t* st){uint32_t h[2];float a[Count];if(!rd(st,h,sizeof h)||h[0]!=0x3144534d||h[1]!=Count||!rd(st,a,sizeof a))return false;for(auto v:a)if(!std::isfinite(v))return false;auto& s=self(p);for(int i=0;i<Count;i++)value(s,i,a[i]);reset(s);notify(s);return true;}
};
void render(Port& e,float* l,float* r,uint32_t n){float p[Count];for(int i=0;i<Count;i++)p[i]=e.get(i);
 bool accented=e.velocity[e.channel][e.note]>=p[P_accent_threshold];
 for(uint32_t i=0;i<n;i++){float sample=e.voice.process((e.note-60)/12.f,e.gate,accented,e.slide,p[P_cutoff],0.f,p[P_resonance],p[P_env_mod],p[P_decay],p[P_accent],p[P_drive],p[P_fine],p[P_blend],p[P_slide_time],p[P_vcf_range],p[P_decay_range],p[P_sustain],p[P_release],p[P_bass_comp]);float output=sample*std::min(p[P_level],.75f)/.75f;if(p[P_level]>.75f){float drive=1.f+(p[P_level]-.75f)*12.f;output=5.f*std::tanh(output/5.f*drive)/std::tanh(drive);}l[i]=r[i]=std::isfinite(output)?std::clamp(output/5.f,-1.f,1.f):0.f;}}
clap_process_status process(const clap_plugin_t* p,const clap_process_t* pr){auto& s=self(p);if(!s.active||!pr->audio_outputs_count||pr->audio_outputs[0].channel_count!=2||!pr->audio_outputs[0].data32)return CLAP_PROCESS_ERROR;auto l=pr->audio_outputs[0].data32[0],r=pr->audio_outputs[0].data32[1];transport(s,pr->transport);uint32_t pos=0;auto in=pr->in_events;
#if defined(__arm__)
 unsigned fp;asm volatile("vmrs %0, fpscr":"=r"(fp));unsigned fz=fp|(1u<<24);asm volatile("vmsr fpscr, %0"::"r"(fz));
#endif
 if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(!e)continue;auto at=std::min(e->time,pr->frames_count);if(at>pos){render(s,l+pos,r+pos,at-pos);pos=at;}event(s,e);}if(pos<pr->frames_count)render(s,l+pos,r+pos,pr->frames_count-pos);
#if defined(__arm__)
 asm volatile("vmsr fpscr, %0"::"r"(fp));
#endif
 return CLAP_PROCESS_CONTINUE;}
const clap_plugin_t* create(const clap_plugin_factory_t*,const clap_host_t* h,const char* id){if(strcmp(id,descriptor.id)||!clap_version_is_compatible(h->clap_version))return nullptr;void* m=calloc(1,sizeof(Port));if(!m)return nullptr;auto s=new(m) Port{};s->host=h;auto& p=s->p;p.desc=&descriptor;p.plugin_data=s;p.init=[](const clap_plugin_t*){return true;};p.destroy=[](const clap_plugin_t* p){auto& s=self(p);s.~Port();free(&s);};
 p.activate=[](const clap_plugin_t* p,double sr,uint32_t,uint32_t){auto& s=self(p);if(sr!=44100&&sr!=48000)return false;s.voice.setSampleRate(sr);reset(s);s.active=true;return true;};p.deactivate=[](const clap_plugin_t* p){self(p).active=false;};p.start_processing=[](const clap_plugin_t* p){return self(p).active;};p.stop_processing=[](const clap_plugin_t*){};p.reset=[](const clap_plugin_t* p){reset(self(p));};p.process=process;
 p.get_extension=[](const clap_plugin_t*,const char* id)->const void*{if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;return nullptr;};p.on_main_thread=[](const clap_plugin_t* p){auto& s=self(p);if(s.changed.exchange(false)&&s.host->get_extension){auto h=(const clap_host_params_t*)s.host->get_extension(s.host,CLAP_EXT_PARAMS);if(h)h->rescan(s.host,CLAP_PARAM_RESCAN_VALUES);}};return &p;}
const clap_plugin_factory_t factory={[](const clap_plugin_factory_t*)->uint32_t{return 1;},[](const clap_plugin_factory_t*,uint32_t i)->const clap_plugin_descriptor_t*{return i?nullptr:&descriptor;},create};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,[](const char*){return true;},[](){},[](const char* id)->const void*{return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?nullptr:&factory;}};
