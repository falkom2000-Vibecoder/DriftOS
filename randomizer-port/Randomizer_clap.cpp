// MIT - CLAP adapter for GreasyCratez Randomizer 0.4.1.
// Original sound engine and generator remain in src/.
#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/ext/tail.h>
#include <new>
#include "src/Randomizer.cpp"
namespace {
const char*const features[]={CLAP_PLUGIN_FEATURE_INSTRUMENT,CLAP_PLUGIN_FEATURE_SYNTHESIZER,CLAP_PLUGIN_FEATURE_STEREO,nullptr};
const clap_plugin_descriptor_t descriptor={CLAP_VERSION,"org.greasycratez.randomizer.sp16","Randomizer","GreasyCratez","https://github.com/GreasyCratez/Randomizer","","","0.1.0-sp16","Four-track generative instrument from Randomizer 0.4.1",features};
struct Port {
 clap_plugin_t p{};
 const clap_host_t* host{};
 Randomizer core;
 std::atomic<bool> pending{false};
 clap_id order[kNumParams]{};
 mpc::MidiEvent queue[256]{};
 int queued=0;
 bool active=false;
 double sr=44100;
 mpc::Transport trans{};
};
Port& self(const clap_plugin_t* p){return *static_cast<Port*>(p->plugin_data);}
bool trigger(clap_id id){return id==kRoll||id==kMutate||id==kUndo||id==kRecall||id==kKill;}
void refresh(Port& s){if(!s.pending.exchange(true)&&s.host->request_callback)s.host->request_callback(s.host);}
void set(Port& s,clap_id id,double v){
 if(id>=kNumParams||!std::isfinite(v))return;
 s.core.set(id,(float)v);
 if(trigger(id)){s.core.applyControls();refresh(s);}
}
void reset(Port& s){s.queued=0;s.core.reset();}
void push(Port& s,uint8_t a,uint8_t b,uint8_t c){
 if(s.queued==256){reset(s);return;}
 auto& m=s.queue[s.queued++];m={};m.size=3;m.data[0]=a;m.data[1]=b;m.data[2]=c;
}
void transport(Port& s,const clap_event_transport_t* t){
 if(!t)return;
 auto& x=s.trans;
 x.playing=(t->flags&CLAP_TRANSPORT_IS_PLAYING)!=0;
 x.tempoValid=(t->flags&CLAP_TRANSPORT_HAS_TEMPO)&&std::isfinite(t->tempo)&&t->tempo>1&&t->tempo<1000;
 if(x.tempoValid)x.bpm=t->tempo;
 x.ppqValid=(t->flags&CLAP_TRANSPORT_HAS_BEATS_TIMELINE)!=0;
 if(x.ppqValid)x.ppqPos=(double)t->song_pos_beats/(double)CLAP_BEATTIME_FACTOR;
}
void event(Port& s,const clap_event_header_t* e){
 if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
 switch(e->type){
 case CLAP_EVENT_NOTE_ON: case CLAP_EVENT_NOTE_OFF: case CLAP_EVENT_NOTE_CHOKE:{
  if(e->size<sizeof(clap_event_note_t))break;
  auto n=reinterpret_cast<const clap_event_note_t*>(e);
  if(e->type==CLAP_EVENT_NOTE_CHOKE){reset(s);break;}
  if(n->key<0){if(e->type==CLAP_EVENT_NOTE_OFF)push(s,0xb0,123,0);break;}
  if(n->key>127)break;
  unsigned ch=n->channel>=0?(n->channel&15):0;
  if(e->type==CLAP_EVENT_NOTE_ON){unsigned vel=(unsigned)std::round(mpc::clamp(n->velocity,0.0,1.0)*127);push(s,0x90|ch,n->key,vel?vel:1);}
  else push(s,0x80|ch,n->key,0);
  break;}
 case CLAP_EVENT_MIDI:{
  if(e->size<sizeof(clap_event_midi_t))break;auto m=reinterpret_cast<const clap_event_midi_t*>(e);
  if((m->data[0]&0xf0)==0xb0&&m->data[1]==120)reset(s);else push(s,m->data[0],m->data[1]&127,m->data[2]&127);break;}
 case CLAP_EVENT_PARAM_VALUE:{if(e->size<sizeof(clap_event_param_value_t))break;auto v=reinterpret_cast<const clap_event_param_value_t*>(e);set(s,v->param_id,v->value);break;}
 case CLAP_EVENT_TRANSPORT:if(e->size>=sizeof(clap_event_transport_t))transport(s,reinterpret_cast<const clap_event_transport_t*>(e));break;
 default:break;
 }
}
const clap_plugin_params_t params={
 [](const clap_plugin_t*)->uint32_t{return kNumParams;},
 [](const clap_plugin_t* p,uint32_t i,clap_param_info_t* info){
  if(i>=kNumParams)return false;auto& s=self(p);const auto id=s.order[i];const auto& d=s.core.param(id);
  *info={};info->id=id;info->flags=d.automatable?CLAP_PARAM_IS_AUTOMATABLE:0;
  if(d.kind!=mpc::Param::Kind::Float)info->flags|=CLAP_PARAM_IS_STEPPED;
  if(d.kind==mpc::Param::Kind::Choice||d.kind==mpc::Param::Kind::Bool)info->flags|=CLAP_PARAM_IS_ENUM;
  info->min_value=d.min;info->max_value=d.max;info->default_value=d.def;
  snprintf(info->name,sizeof info->name,"%s",d.name.c_str());
  if(id>=kMixBase)snprintf(info->module,sizeof info->module,"Mixer %c",'A'+(id-kMixBase)/kMixParams);
  else if(id>=kTrackBase&&id<kKill)snprintf(info->module,sizeof info->module,"Track %c",'A'+(id-kTrackBase)/kTrackParams);
  else if(id>=kDlyTime&&id<=kWidth)snprintf(info->module,sizeof info->module,"Effects");
  else snprintf(info->module,sizeof info->module,"Main");
  return true;
 },
 [](const clap_plugin_t* p,clap_id id,double* v){if(id>=kNumParams)return false;*v=self(p).core.get(id);return true;},
 [](const clap_plugin_t* p,clap_id id,double v,char* out,uint32_t len){
  if(id>=kNumParams||!len||!std::isfinite(v))return false;
  auto& s=self(p);auto& d=s.core.param(id);float f=mpc::clamp((float)v,d.min,d.max);
  mpc::Text custom;
  if(static_cast<mpc::Plugin&>(s.core).formatValue(id,f,custom))snprintf(out,len,"%s",custom.c_str());
  else if(trigger(id))snprintf(out,len,"%s",f>=.5f?"GO":"READY");
  else if(d.kind==mpc::Param::Kind::Choice)snprintf(out,len,"%s",d.choices[mpc::clamp((int)std::lround(f),0,d.choices.size()-1)]);
  else if(d.kind==mpc::Param::Kind::Bool)snprintf(out,len,"%s",f>=.5f?"On":"Off");
  else snprintf(out,len,"%.*f%s%s",d.decimals,f,*d.unit.c_str()?" ":"",d.unit.c_str());
  return true;
 },nullptr,
 [](const clap_plugin_t* p,const clap_input_events_t* in,const clap_output_events_t*){if(in)for(uint32_t i=0;i<in->size(in);i++)event(self(p),in->get(in,i));}
};
const clap_plugin_audio_ports_t audio={
 [](const clap_plugin_t*,bool in)->uint32_t{return in?0:1;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_audio_port_info_t* n){if(i||in)return false;*n={};n->id=0;snprintf(n->name,sizeof n->name,"Stereo");n->flags=CLAP_AUDIO_PORT_IS_MAIN;n->channel_count=2;n->port_type=CLAP_PORT_STEREO;n->in_place_pair=CLAP_INVALID_ID;return true;}
};
const clap_plugin_note_ports_t notes={
 [](const clap_plugin_t*,bool in)->uint32_t{return in?1:0;},
 [](const clap_plugin_t*,uint32_t i,bool in,clap_note_port_info_t* n){if(i||!in)return false;*n={};n->id=0;n->supported_dialects=CLAP_NOTE_DIALECT_CLAP|CLAP_NOTE_DIALECT_MIDI;n->preferred_dialect=CLAP_NOTE_DIALECT_MIDI;snprintf(n->name,sizeof n->name,"Notes");return true;}
};
bool writeAll(const clap_ostream_t* st,const void* ptr,size_t n){auto c=(const char*)ptr;while(n){auto a=st->write(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
bool readAll(const clap_istream_t* st,void* ptr,size_t n){auto c=(char*)ptr;while(n){auto a=st->read(st,c,n);if(a<=0||uint64_t(a)>n)return false;c+=a;n-=a;}return true;}
const clap_plugin_state_t state={
 [](const clap_plugin_t* p,const clap_ostream_t* st){
  uint32_t head[2]={0x31444e52,kNumParams};float vals[kNumParams];auto& s=self(p);for(int i=0;i<kNumParams;i++)vals[i]=trigger(i)?0:s.core.get(i);
  return writeAll(st,head,sizeof head)&&writeAll(st,vals,sizeof vals);
 },
 [](const clap_plugin_t* p,const clap_istream_t* st){
  uint32_t head[2];float vals[kNumParams];if(!readAll(st,head,sizeof head)||head[0]!=0x31444e52||head[1]!=kNumParams||!readAll(st,vals,sizeof vals))return false;
  for(float v:vals)if(!std::isfinite(v))return false;auto& s=self(p);
  for(int i=0;i<kNumParams;i++)s.core.set(i,trigger(i)?0:vals[i]);s.core.clearHistory();reset(s);refresh(s);return true;
 }
};
const clap_plugin_tail_t tail={[](const clap_plugin_t*)->uint32_t{return 44100*15;}};
void render(Port& s,float* l,float* r,uint32_t frames){
 while(frames){
  int n=frames>64?64:frames;float* out[]={l,r};mpc::ProcessContext ctx{};
  ctx.numFrames=n;ctx.outputs=out;ctx.numOutputs=2;ctx.numMidiEvents=s.queued;ctx.midi=s.queue;ctx.transport=s.trans;
  s.core.process(ctx);s.queued=0;
  if(s.trans.ppqValid&&s.trans.playing)s.trans.ppqPos+=n*s.trans.bpm/(60*s.sr);
  frames-=n;l+=n;r+=n;
 }
}
clap_process_status process(const clap_plugin_t* p,const clap_process_t* pr){
 auto& s=self(p);if(!s.active||!pr->audio_outputs_count||pr->audio_outputs[0].channel_count!=2||!pr->audio_outputs[0].data32)return CLAP_PROCESS_ERROR;
 auto l=pr->audio_outputs[0].data32[0],r=pr->audio_outputs[0].data32[1];
 if(pr->transport)transport(s,pr->transport);else{s.trans.playing=false;s.trans.ppqValid=false;}
 uint32_t pos=0;auto in=pr->in_events;
#if defined(__arm__)
 unsigned fpscr;__asm__ volatile("vmrs %0, fpscr":"=r"(fpscr));unsigned fz=fpscr|(1u<<24);__asm__ volatile("vmsr fpscr, %0"::"r"(fz));
#endif
 if(in)for(uint32_t i=0;i<in->size(in);i++){auto e=in->get(in,i);if(!e)continue;uint32_t at=e->time>pr->frames_count?pr->frames_count:e->time;if(at>pos){render(s,l+pos,r+pos,at-pos);pos=at;}event(s,e);}
 if(pos<pr->frames_count)render(s,l+pos,r+pos,pr->frames_count-pos);
#if defined(__arm__)
 __asm__ volatile("vmsr fpscr, %0"::"r"(fpscr));
#endif
 if(s.core.changed.exchange(false))refresh(s);
 // Transport/Always mode is a sequencer; the host must keep calling it.
 return CLAP_PROCESS_CONTINUE;
}
const clap_plugin_t* create(const clap_plugin_factory_t*,const clap_host_t* h,const char* id){
 if(strcmp(descriptor.id,id)||!clap_version_is_compatible(h->clap_version))return nullptr;
 void* mem=calloc(1,sizeof(Port));if(!mem)return nullptr;auto s=new(mem) Port{};s->host=h;
 static const clap_id first[]={kRoll,kStyle,kMutate,kUndo,kRecall,kPlay,kVolume,kKill,kKeys,kTonic,kScale,kTempoSrc};
 unsigned n=0;for(auto i:first)s->order[n++]=i;
 for(unsigned i=0;i<kNumParams;i++){bool has=false;for(auto j:first)if(i==j)has=true;if(!has)s->order[n++]=i;}
 auto& p=s->p;p.desc=&descriptor;p.plugin_data=s;
 p.init=[](const clap_plugin_t* p){return self(p).core.numParams()==kNumParams;};
 p.destroy=[](const clap_plugin_t* p){auto& s=self(p);s.~Port();free(&s);};
 p.activate=[](const clap_plugin_t* p,double sr,uint32_t,uint32_t max){auto& s=self(p);if(!std::isfinite(sr)||sr<8000||sr>96000)return false;s.sr=sr;s.core.prepare(sr,max);s.active=s.core.ready();return s.active;};
 p.deactivate=[](const clap_plugin_t* p){self(p).active=false;};
 p.start_processing=[](const clap_plugin_t* p){return self(p).active;};p.stop_processing=[](const clap_plugin_t*){};
 p.reset=[](const clap_plugin_t* p){reset(self(p));};
 p.process=process;
 p.get_extension=[](const clap_plugin_t*,const char* id)->const void*{if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;if(!strcmp(id,CLAP_EXT_TAIL))return &tail;return nullptr;};
 p.on_main_thread=[](const clap_plugin_t* p){auto& s=self(p);if(s.pending.exchange(false)&&s.host->get_extension){auto h=static_cast<const clap_host_params_t*>(s.host->get_extension(s.host,CLAP_EXT_PARAMS));if(h)h->rescan(s.host,CLAP_PARAM_RESCAN_VALUES);}};
 return &p;
}
const clap_plugin_factory_t factory={[](const clap_plugin_factory_t*)->uint32_t{return 1;},[](const clap_plugin_factory_t*,uint32_t i)->const clap_plugin_descriptor_t*{return i?nullptr:&descriptor;},create};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION,[](const char*){return true;},[](){},[](const char* id)->const void*{return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?nullptr:&factory;}};
