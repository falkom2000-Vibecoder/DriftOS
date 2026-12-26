#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <dlfcn.h>
#include <cstdio>
#include <cmath>
#include <cassert>
#include <cstring>
#include "src/randomizer_params.h"
using namespace dz;
static const clap_event_header_t* current;
struct Buffer{unsigned char data[4096];size_t pos=0,n=0;};
int main(int argc,char** argv){
 assert(argc==2);void* so=dlopen(argv[1],RTLD_NOW);if(!so){puts(dlerror());return 2;}
 auto e=(const clap_plugin_entry_t*)dlsym(so,"clap_entry");assert(e&&e->init(argv[1]));
 auto f=(const clap_plugin_factory_t*)e->get_factory(CLAP_PLUGIN_FACTORY_ID);assert(f&&f->get_plugin_count(f)==1);
 clap_host_t h={};h.clap_version=CLAP_VERSION;h.name="Randomizer test";h.vendor="Test";h.url="";h.version="1";h.get_extension=[](const clap_host_t*,const char*)->const void*{return nullptr;};h.request_restart=[](const clap_host_t*){};h.request_process=h.request_restart;h.request_callback=h.request_restart;
 auto p=f->create_plugin(f,&h,f->get_plugin_descriptor(f,0)->id);assert(p&&p->init(p)&&p->activate(p,44100,64,64)&&p->start_processing(p));
 auto pa=(const clap_plugin_params_t*)p->get_extension(p,CLAP_EXT_PARAMS);assert(pa->count(p)==236);
 bool seen[kNumParams]={};for(int i=0;i<kNumParams;i++){clap_param_info_t pi={};assert(pa->get_info(p,i,&pi)&&pi.id<kNumParams&&!seen[pi.id]);seen[pi.id]=true;assert(pi.min_value<=pi.default_value&&pi.default_value<=pi.max_value);}
 clap_input_events_t in={};in.size=[](const clap_input_events_t*)->uint32_t{return current?1:0;};in.get=[](const clap_input_events_t*,uint32_t)->const clap_event_header_t*{return current;};
 auto set=[&](int id,double a){clap_event_param_value_t v={};v.header={sizeof v,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0};v.param_id=id;v.value=a;current=&v.header;pa->flush(p,&in,nullptr);current=nullptr;};
 auto get=[&](int id){double a;assert(pa->get_value(p,id,&a));return a;};
 float l[64],r[64];float* chans[]={l,r};clap_audio_buffer_t out={};out.data32=chans;out.channel_count=2;
 clap_process_t pr={};pr.frames_count=64;pr.audio_outputs=&out;pr.audio_outputs_count=1;pr.in_events=&in;
 clap_event_transport_t tr={};tr.header={sizeof tr,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_TRANSPORT,0};tr.flags=CLAP_TRANSPORT_HAS_TEMPO|CLAP_TRANSPORT_HAS_BEATS_TIMELINE|CLAP_TRANSPORT_IS_PLAYING;tr.tempo=120;
 auto render=[&](int blocks){float peak=0;for(int b=0;b<blocks;b++){if(pr.transport)tr.song_pos_beats=(clap_beattime)(b*64.0*2/44100.0*CLAP_BEATTIME_FACTOR);assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);current=nullptr;for(int i=0;i<64;i++){assert(std::isfinite(l[i])&&std::isfinite(r[i]));peak=fmaxf(peak,fmaxf(fabsf(l[i]),fabsf(r[i])));}}return peak;};
 p->reset(p);pr.transport=&tr;assert(render(360)>0.00001f);pr.transport=nullptr;puts("PASS: transport playback");
 const double orig=get(kIdea);set(mp(0,mVol),-12);set(kRoll,1);const double roll=get(kIdea);assert(orig!=roll&&get(kRoll)==0&&get(mp(0,mVol))==-12);set(kRecall,1);assert(get(kIdea)==orig);set(kRecall,1);assert(get(kIdea)==roll);set(kMutate,1);assert(get(kMutate)==0);set(kUndo,1);assert(get(kIdea)==roll);puts("PASS: randomize, recall and undo");
 Buffer buf;auto st=(const clap_plugin_state_t*)p->get_extension(p,CLAP_EXT_STATE);clap_ostream_t os={&buf,[](const clap_ostream_t* s,const void* d,uint64_t n)->int64_t{auto& b=*static_cast<Buffer*>(s->ctx);if(n>sizeof(b.data)-b.n)return -1;memcpy(b.data+b.n,d,n);b.n+=n;return n;}};clap_istream_t is={&buf,[](const clap_istream_t* s,void* d,uint64_t n)->int64_t{auto& b=*static_cast<Buffer*>(s->ctx);if(n>b.n-b.pos)return -1;memcpy(d,b.data+b.pos,n);b.pos+=n;return n;}};
 assert(st->save(p,&os));set(kIdea,0);assert(st->load(p,&is));assert(get(kIdea)==roll);puts("PASS: state roundtrip");
 set(kKeys,1);set(kPlay,0);set(kVolume,-6);set(kType,0);set(kDlyMix,0);set(kRevMix,0);for(int t=0;t<4;t++)set(tp(t,tOn),t==0);set(mp(0,mVol),0);set(mp(0,mFlt),0);set(tp(0,tLevel),80);set(tp(0,tFType),4);set(tp(0,tAttack),1);set(tp(0,tDecay),250);set(tp(0,tSustain),70);set(tp(0,tRelease),200);set(tp(0,tOctave),0);
 clap_event_note_t n={};n.header={sizeof n,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_NOTE_ON,0};n.key=60;n.velocity=.8;n.note_id=-1;
 for(int k=0;k<kNumEngines;k++){p->reset(p);set(tp(0,tEngine),k);current=&n.header;float peak=render(150);assert(peak>0.00001f);printf("%02d %s peak %.5f\n",k,kEngineNames[k],peak);}
 p->stop_processing(p);p->deactivate(p);p->destroy(p);e->deinit();dlclose(so);puts("PASS: 13 engines and 236 parameters");return 0;
}
