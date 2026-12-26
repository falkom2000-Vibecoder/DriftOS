// MIT - original Super Arp core, CLAP adapter for DriftOS experimental MIDI routing.
#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
extern "C" {
#include "host/midi_fx_api_v1.h"
#include "host/plugin_api_v1.h"
midi_fx_api_v1_t* move_midi_fx_init(const host_api_v1_t*);
}
namespace {
const char*const features[]={CLAP_PLUGIN_FEATURE_INSTRUMENT,CLAP_PLUGIN_FEATURE_NOTE_EFFECT,"sixteen-track-midi-routing-v1",nullptr};
const clap_plugin_descriptor_t desc={CLAP_VERSION,"org.handcraftedcc.superarp.sp16","Super Arp","Handcrafted Media","https://github.com/saustin2010/mpc-vst-superarp","","","0.1.0-sp16","MIDI arpeggiator for DriftOS track routing v1",features};
struct Def{const char*key,*name;int lo,hi,def,n;const char*labels[40];const char*send[40];};
const Def defs[]={
#include "params.inc"
};
constexpr unsigned N=sizeof(defs)/sizeof(*defs), Max=128;
struct Port{
 clap_plugin_t p{};midi_fx_api_v1_t* api{};void* mod{};std::atomic<int> val[N];int applied[N]{};
 bool active=false,playing=false,known=false,panic=false;double sr=44100,bpm=120,phase=0;
 int target=1;const clap_output_events_t* out=nullptr;
 Port(){for(unsigned i=0;i<N;i++){val[i].store(defs[i].def);applied[i]=-99999;}}
};
Port& self(const clap_plugin_t* p){return *static_cast<Port*>(p->plugin_data);}
void output(Port& s,uint32_t t,int port,unsigned a,unsigned b,unsigned c){
 if(!s.out||!s.out->try_push)return;
 if((a&0xf0)!=0x80&&(a&0xf0)!=0x90&& !((a&0xf0)==0xb0&&(b==120||b==123)))return;
 clap_event_midi_t ev{};ev.header.size=sizeof ev;ev.header.time=t;ev.header.space_id=CLAP_CORE_EVENT_SPACE_ID;ev.header.type=CLAP_EVENT_MIDI;ev.port_index=port;ev.data[0]=a;ev.data[1]=b;ev.data[2]=c;s.out->try_push(s.out,&ev.header);
}
void feed(Port& s,uint32_t t,unsigned a,unsigned b=0,unsigned c=0,int len=3){
 uint8_t m[3]={uint8_t(a),uint8_t(b),uint8_t(c)},out[Max][3];int lens[Max];
 int n=s.api->process_midi(s.mod,m,len,out,lens,Max);
 for(int i=0;i<n&&i<int(Max);i++)if(lens[i]==3)output(s,t,s.target,out[i][0],out[i][1],out[i][2]);
}
void alloff(Port& s,uint32_t t){feed(s,t,0xfc,0,0,1);output(s,t,s.target,0xb0,123,0);}
void apply(Port& s,uint32_t t){
 for(unsigned i=0;i<N;i++){
  int v=s.val[i].load(std::memory_order_relaxed);if(v==s.applied[i])continue;
  if(i==0){if(s.applied[i]!=-99999)output(s,t,s.target,0xb0,123,0);s.target=v;}
  else{
   char b[32];const auto& d=defs[i];const char* a=d.n?d.send[v]:b;
   if(!d.n)snprintf(b,sizeof b,"%d",v);
   if(!strcmp(d.key,"sync")&&s.applied[i]!=-99999){alloff(s,t);s.known=false;}
   s.api->set_param(s.mod,d.key,a);
  }
  s.applied[i]=v;
 }
}
void set(Port& s,clap_id id,double v){if(id<N&&std::isfinite(v))s.val[id].store(int(std::clamp(std::round(v),double(defs[id].lo),double(defs[id].hi))),std::memory_order_relaxed);}
void transport(Port& s,const clap_event_transport_t* tr,uint32_t t){
 bool play=tr&&(tr->flags&CLAP_TRANSPORT_IS_PLAYING);
 if(tr&&(tr->flags&CLAP_TRANSPORT_HAS_TEMPO)&&std::isfinite(tr->tempo)&&tr->tempo>0)s.bpm=std::clamp(tr->tempo,10.,999.);
 if(!s.known||play!=s.playing){
  if(play){s.phase=0;feed(s,t,0xfa,0,0,1);feed(s,t,0xf8,0,0,1);}
  else if(s.known)alloff(s,t);
  else { // initialise clock mode as stopped, without unnecessarily losing subsequent pad notes
   feed(s,t,0xfc,0,0,1);
  }
  s.playing=play;s.known=true;
 }
}
void tick(Port& s,uint32_t t,unsigned frames){
 if(!frames)return;
 if(s.playing){s.phase+=frames*s.bpm*24./(60.*s.sr);while(s.phase>=1){s.phase-=1;feed(s,t,0xf8,0,0,1);}}
 uint8_t out[Max][3];int lens[Max];int n=s.api->tick(s.mod,frames,int(s.sr),out,lens,Max);
 for(int i=0;i<n&&i<int(Max);i++)if(lens[i]==3)output(s,t,s.target,out[i][0],out[i][1],out[i][2]);
}
void event(Port& s,const clap_event_header_t* e,uint32_t t){
 if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
 switch(e->type){
 case CLAP_EVENT_PARAM_VALUE:{if(e->size<sizeof(clap_event_param_value_t))break;auto v=(const clap_event_param_value_t*)e;set(s,v->param_id,v->value);apply(s,t);break;}
 case CLAP_EVENT_MIDI:{if(e->size<sizeof(clap_event_midi_t))break;auto m=(const clap_event_midi_t*)e;unsigned a=m->data[0],b=m->data[1]&127,c=m->data[2]&127;
 if((a&0xf0)==0xb0&&(b==120||b==123)){alloff(s,t);s.known=false;}
 else if((a&0xf0)==0x80||(a&0xf0)==0x90)feed(s,t,a,b,c);break;}
 case CLAP_EVENT_NOTE_ON:case CLAP_EVENT_NOTE_OFF:case CLAP_EVENT_NOTE_CHOKE:{if(e->size<sizeof(clap_event_note_t))break;auto n=(const clap_event_note_t*)e;
 if(n->key<0||e->type==CLAP_EVENT_NOTE_CHOKE){alloff(s,t);s.known=false;break;}
 if(n->key>127)break;unsigned a=e->type==CLAP_EVENT_NOTE_ON?0x90:0x80;feed(s,t,a,n->key,a==0x90?std::max(1,int(std::round(std::clamp(n->velocity,0.,1.)*127))):0);break;}
 case CLAP_EVENT_TRANSPORT:if(e->size>=sizeof(clap_event_transport_t))transport(s,(const clap_event_transport_t*)e,t);break;
 }
}
const clap_plugin_params_t params={
 [](const clap_plugin_t*)->uint32_t{return N;},
 [](const clap_plugin_t*,uint32_t i,clap_param_info_t* p){if(i>=N)return false;const auto& d=defs[i];*p={};p->id=i;p->flags=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_AUTOMATABLE|(d.n?CLAP_PARAM_IS_ENUM:0);p->min_value=d.lo;p->max_value=d.hi;p->default_value=d.def;snprintf(p->name,sizeof p->name,"%s",d.name);return true;},
 [](const clap_plugin_t* p,clap_id id,double* v){if(id>=N)return false;*v=self(p).val[id].load();return true;},
 [](const clap_plugin_t*,clap_id id,double v,char* out,uint32_t len){if(id>=N||!len||!std::isfinite(v))return false;auto& d=defs[id];int i=int(std::clamp(std::round(v),double(d.lo),double(d.hi)));if(d.n)snprintf(out,len,"%s",d.labels[i]);else snprintf(out,len,"%d",i);return true;},nullptr,
 [](const clap_plugin_t* p,const clap_input_events_t* in,const clap_output_events_t*){if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(e&&e->space_id==CLAP_CORE_EVENT_SPACE_ID&&e->type==CLAP_EVENT_PARAM_VALUE&&e->size>=sizeof(clap_event_param_value_t)){auto v=(const clap_event_param_value_t*)e;set(self(p),v->param_id,v->value);}}}
};
const clap_plugin_audio_ports_t audio={[](const clap_plugin_t*,bool i)->uint32_t{return i?0:1;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_audio_port_info_t* p){if(i||in)return false;*p={};p->id=0;p->channel_count=2;p->flags=CLAP_AUDIO_PORT_IS_MAIN;p->port_type=CLAP_PORT_STEREO;p->in_place_pair=CLAP_INVALID_ID;snprintf(p->name,sizeof p->name,"Silent stereo");return true;}};
const clap_plugin_note_ports_t notes={[](const clap_plugin_t*,bool in)->uint32_t{return in?1:16;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_note_port_info_t* p){if(i>=(in?1u:16u))return false;*p={};p->id=i;p->supported_dialects=CLAP_NOTE_DIALECT_MIDI;p->preferred_dialect=CLAP_NOTE_DIALECT_MIDI;if(in)snprintf(p->name,sizeof p->name,"Input");else snprintf(p->name,sizeof p->name,"Track %u",i+1);return true;}};
bool wr(const clap_ostream_t* st,const void* ptr,size_t n){auto c=(const char*)ptr;while(n){auto a=st->write(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
bool rd(const clap_istream_t* st,void* ptr,size_t n){auto c=(char*)ptr;while(n){auto a=st->read(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
const clap_plugin_state_t state={
 [](const clap_plugin_t* p,const clap_ostream_t* st){uint32_t h[2]={0x41525031,N};int32_t a[N];for(unsigned i=0;i<N;i++)a[i]=self(p).val[i].load();return wr(st,h,sizeof h)&&wr(st,a,sizeof a);},
 [](const clap_plugin_t* p,const clap_istream_t* st){uint32_t h[2];int32_t a[N];if(!rd(st,h,sizeof h)||h[0]!=0x41525031||h[1]!=N||!rd(st,a,sizeof a))return false;for(unsigned i=0;i<N;i++)if(a[i]<defs[i].lo||a[i]>defs[i].hi)return false;for(unsigned i=0;i<N;i++)set(self(p),i,a[i]);return true;}
};
clap_process_status process(const clap_plugin_t* p,const clap_process_t* pr){
 auto& s=self(p);if(!s.active)return CLAP_PROCESS_ERROR;
 for(unsigned b=0;b<pr->audio_outputs_count;b++){auto& o=pr->audio_outputs[b];if(o.data32)for(unsigned c=0;c<o.channel_count;c++)std::memset(o.data32[c],0,pr->frames_count*sizeof(float));if(o.data64)for(unsigned c=0;c<o.channel_count;c++)std::memset(o.data64[c],0,pr->frames_count*sizeof(double));}
 if(!pr->frames_count)return CLAP_PROCESS_CONTINUE;
 s.out=pr->out_events;apply(s,0);if(s.panic){alloff(s,0);s.panic=false;s.known=false;}transport(s,pr->transport,0);
 uint32_t pos=0,lim=pr->frames_count-1;auto in=pr->in_events;
 if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(!e)continue;auto at=std::clamp(e->time,pos,lim);if(at>pos){tick(s,at-1,at-pos);pos=at;}event(s,e,at);}
 if(pos<pr->frames_count)tick(s,lim,pr->frames_count-pos);
 s.out=nullptr;return CLAP_PROCESS_CONTINUE;
}
const clap_plugin_t* create(const clap_plugin_factory_t*,const clap_host_t* h,const char* id){
 if(strcmp(id,desc.id)||!clap_version_is_compatible(h->clap_version))return nullptr;
 void* m=calloc(1,sizeof(Port));if(!m)return nullptr;auto s=new(m) Port{};
 auto& p=s->p;p.desc=&desc;p.plugin_data=s;
 p.init=[](const clap_plugin_t* p){auto& s=self(p);s.api=move_midi_fx_init(nullptr);s.mod=s.api->create_instance(nullptr,nullptr);return s.mod!=nullptr;};
 p.destroy=[](const clap_plugin_t* p){auto& s=self(p);if(s.mod)s.api->destroy_instance(s.mod);s.~Port();free(&s);};
 p.activate=[](const clap_plugin_t* p,double sr,uint32_t,uint32_t){auto& s=self(p);if(sr!=44100&&sr!=48000)return false;s.sr=sr;s.known=false;s.active=true;s.panic=true;return true;};
 p.deactivate=[](const clap_plugin_t* p){self(p).active=false;};
 p.start_processing=[](const clap_plugin_t* p){return self(p).active;};p.stop_processing=[](const clap_plugin_t*){};
 p.reset=[](const clap_plugin_t* p){self(p).panic=true;};p.process=process;
 p.get_extension=[](const clap_plugin_t*,const char* id)->const void*{if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;return nullptr;};
 p.on_main_thread=[](const clap_plugin_t*){};return &p;
}
const clap_plugin_factory_t factory={[](const clap_plugin_factory_t*)->uint32_t{return 1;},[](const clap_plugin_factory_t*,uint32_t i)->const clap_plugin_descriptor_t*{return i?nullptr:&desc;},create};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,[](const char*){return true;},[](){},[](const char* id)->const void*{return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?nullptr:&factory;}};
