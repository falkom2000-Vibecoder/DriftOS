#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cassert>
#include <cstring>
#include <initializer_list>
static const clap_event_header_t* current;
int main(int argc,char** argv){
 assert(argc==2);void* so=dlopen(argv[1],RTLD_NOW);if(!so){puts(dlerror());return 2;}
 auto e=(const clap_plugin_entry_t*)dlsym(so,"clap_entry");assert(e&&e->init(argv[1]));
 auto f=(const clap_plugin_factory_t*)e->get_factory(CLAP_PLUGIN_FACTORY_ID);assert(f&&f->get_plugin_count(f)==1);
 clap_host_t h={};h.clap_version=CLAP_VERSION;h.name="Acid303 test";h.vendor="Test";h.url="";h.version="1";h.get_extension=[](const clap_host_t*,const char*)->const void*{return nullptr;};h.request_restart=[](const clap_host_t*){};h.request_process=h.request_restart;h.request_callback=h.request_restart;
 auto p=f->create_plugin(f,&h,f->get_plugin_descriptor(f,0)->id);assert(p&&p->init(p)&&p->activate(p,44100,64,64)&&p->start_processing(p));
 auto pa=(const clap_plugin_params_t*)p->get_extension(p,CLAP_EXT_PARAMS);assert(pa->count(p)==30);
 clap_param_info_t pi={};assert(pa->get_info(p,0,&pi)&&pi.max_value==23);
 clap_input_events_t in={};in.size=[](const clap_input_events_t*)->uint32_t{return current?1:0;};in.get=[](const clap_input_events_t*,uint32_t)->const clap_event_header_t*{return current;};
 float l[64],r[64];float* chans[]={l,r};clap_audio_buffer_t out={};out.data32=chans;out.channel_count=2;
 clap_process_t pr={};pr.frames_count=64;pr.audio_outputs=&out;pr.audio_outputs_count=1;pr.in_events=&in;
 clap_event_note_t n={};n.header={sizeof n,32,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_NOTE_ON,0};n.key=60;n.velocity=.8;n.note_id=-1;
 clap_event_param_value_t v={};v.header={sizeof v,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0};v.param_id=pi.id;
 for(int k=0;k<24;k++){v.value=k;current=&v.header;pa->flush(p,&in,nullptr);current=nullptr;char name[64];assert(pa->value_to_text(p,pi.id,k,name,sizeof name)&&name[0]);double got;assert(pa->get_value(p,pi.id,&got)&&got==k);}
 v.value=0;current=&v.header;pa->flush(p,&in,nullptr);current=nullptr;
 clap_param_info_t quality;assert(pa->get_info(p,6,&quality)&&strcmp(quality.name,"Quality")==0);v.param_id=quality.id;
 for(int k: {3,2,0}){p->reset(p);v.value=k;current=&v.header;pa->flush(p,&in,nullptr);current=&n.header;assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);current=nullptr;float peak=0;for(int b=0;b<120;b++){assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);for(int i=0;i<64;i++){assert(std::isfinite(l[i])&&std::isfinite(r[i]));peak=fmaxf(peak,fabsf(l[i]));}}assert(peak>0.00001f);printf("quality %d peak %.5f\n",k,peak);}
  v.param_id=quality.id;v.value=3;current=&v.header;pa->flush(p,&in,nullptr);current=nullptr;v.param_id=pi.id;
 for(int k=0;k<24;k++){p->reset(p);v.value=k;current=&v.header;pa->flush(p,&in,nullptr);current=&n.header;assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);current=nullptr;float peak=0;for(int b=0;b<160;b++){assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);for(int i=0;i<64;i++){assert(std::isfinite(l[i])&&std::isfinite(r[i]));peak=fmaxf(peak,fabsf(l[i]));}}assert(peak>0.00001f);printf("patch %d peak %.5f\n",k,peak);}
  p->reset(p);p->stop_processing(p);p->deactivate(p);p->destroy(p);e->deinit();dlclose(so);puts("PASS: 24 patch choices and all three render modes");return 0;
}
