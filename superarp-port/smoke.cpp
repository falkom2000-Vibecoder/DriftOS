#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/params.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/state.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <vector>
#include <cassert>
struct Ev {std::vector<const clap_event_header_t*> e; clap_input_events_t in{this,[](const clap_input_events_t* p)->uint32_t{return static_cast<Ev*>(p->ctx)->e.size();},[](const clap_input_events_t* p,uint32_t i)->const clap_event_header_t*{return static_cast<Ev*>(p->ctx)->e[i];}};};
struct Out {int ons[16]{},offs[16]{},panics[16]{};uint32_t last=0;clap_output_events_t out{this,[](const clap_output_events_t* p,const clap_event_header_t* e){auto& s=*static_cast<Out*>(p->ctx);assert(e->time<64&&e->time>=s.last);s.last=e->time;assert(e->type==CLAP_EVENT_MIDI);auto m=(const clap_event_midi_t*)e;assert(m->port_index<16);int t=m->port_index;if((m->data[0]&0xf0)==0x90&&m->data[2])s.ons[t]++;else if((m->data[0]&0xf0)==0x80)s.offs[t]++;else if((m->data[0]&0xf0)==0xb0)s.panics[t]++;return true;}};};
int main(int argc,char** argv){
 assert(argc==2);void* h=dlopen(argv[1],RTLD_NOW);if(!h){puts(dlerror());return 2;}auto e=(const clap_plugin_entry_t*)dlsym(h,"clap_entry");assert(e&&e->init(argv[1]));auto f=(const clap_plugin_factory_t*)e->get_factory(CLAP_PLUGIN_FACTORY_ID);assert(f&&f->get_plugin_count(f)==1);clap_host_t host{};host.clap_version=CLAP_VERSION;host.name="smoke";host.vendor="test";host.url="";host.version="1";auto p=f->create_plugin(f,&host,f->get_plugin_descriptor(f,0)->id);assert(p&&p->init(p)&&p->activate(p,44100,64,64)&&p->start_processing(p));
 auto params=(const clap_plugin_params_t*)p->get_extension(p,CLAP_EXT_PARAMS);assert(params&&params->count(p)>=35);auto np=(const clap_plugin_note_ports_t*)p->get_extension(p,CLAP_EXT_NOTE_PORTS);assert(np&&np->count(p,false)==16);
 float l[64],r[64];float* ch[]={l,r};clap_audio_buffer_t audio{};audio.data32=ch;audio.channel_count=2;Ev in;Out out;clap_event_transport_t tr{};tr.header.size=sizeof tr;tr.header.type=CLAP_EVENT_TRANSPORT;tr.flags=CLAP_TRANSPORT_IS_PLAYING|CLAP_TRANSPORT_HAS_TEMPO|CLAP_TRANSPORT_HAS_BEATS_TIMELINE;tr.tempo=120;
 clap_process_t pr{};pr.frames_count=64;pr.transport=&tr;pr.audio_outputs=&audio;pr.audio_outputs_count=1;pr.in_events=&in.in;pr.out_events=&out.out;
 auto block=[&](){out.last=0;for(int j=0;j<64;j++)l[j]=r[j]=99;assert(p->process(p,&pr)==CLAP_PROCESS_CONTINUE);for(int j=0;j<64;j++)assert(l[j]==0&&r[j]==0);pr.steady_time+=64;in.e.clear();};
 clap_event_midi_t n{};n.header.size=sizeof n;n.header.type=CLAP_EVENT_MIDI;n.data[0]=0x90;n.data[1]=60;n.data[2]=100;in.e.push_back(&n.header);block();for(int j=0;j<400;j++)block();
 printf("Track 2 on/off %d/%d\n",out.ons[1],out.offs[1]);assert(out.ons[1]>2&&out.offs[1]>1);
 clap_event_param_value_t v{};v.header.size=sizeof v;v.header.type=CLAP_EVENT_PARAM_VALUE;v.param_id=0;v.value=4;in.e.push_back(&v.header);int oldpan=out.panics[1];block();assert(out.panics[1]>oldpan);for(int j=0;j<400;j++)block();assert(out.ons[4]>2);
 tr.flags&=~CLAP_TRANSPORT_IS_PLAYING;int old=out.ons[4];block();assert(out.panics[4]);for(int j=0;j<300;j++)block();assert(out.ons[4]==old);
 // exercise internal free-running mode while stopped
 v.param_id=6;v.value=0;in.e.push_back(&v.header);block();in.e.push_back(&n.header);block();for(int j=0;j<400;j++)block();assert(out.ons[4]>old);
 n.data[0]=0x80;n.data[2]=0;in.e.push_back(&n.header);block();int old2=out.ons[4];for(int j=0;j<300;j++)block();assert(out.ons[4]==old2);
 p->stop_processing(p);p->deactivate(p);p->destroy(p);e->deinit();dlclose(h);printf("Super Arp smoke OK: sync, target switch, release, silence, %d note-ons on target 5\n",out.ons[4]);}
