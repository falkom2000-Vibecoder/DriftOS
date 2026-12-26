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
static const clap_event_header_t* current;
int main(int argc,char** argv){
 assert(argc==2);void* so=dlopen(argv[1],RTLD_NOW);if(!so){puts(dlerror());return 2;}
 auto e=(const clap_plugin_entry_t*)dlsym(so,"clap_entry");assert(e&&e->init(argv[1]));
 auto f=(const clap_plugin_factory_t*)e->get_factory(CLAP_PLUGIN_FACTORY_ID);assert(f&&f->get_plugin_count(f)==1);
 clap_host_t h={};h.clap_version=CLAP_VERSION;h.name="NuSaw test";h.vendor="Test";h.url="";h.version="1";h.get_extension=[](const clap_host_t*,const char*)->const void*{return nullptr;};h.request_restart=[](const clap_host_t*){};h.request_process=h.request_restart;h.request_callback=h.request_restart;
 auto p=f->create_plugin(f,&h,f->get_plugin_descriptor(f,0)->id);assert(p&&p->init(p)&&p->activate(p,44100,64,64)&&p->start_processing(p));
 auto pa=(const clap_plugin_params_t*)p->get_extension(p,CLAP_EXT_PARAMS);assert(pa->count(p)==185);
 clap_param_info_t pi={};assert(pa->get_info(p,0,&pi)&&pi.max_value==63);
 clap_input_events_t in={};in.size=[](const clap_input_events_t*)->uint32_t{return current?1:0;};in.get=[](const clap_input_events_t*,uint32_t)->const clap_event_header_t*{return current;};
 float l[64],r[64];float* chans[]={l,r};clap_audio_buffer_t out={};out.data32=chans;out.channel_count=2;
 clap_process_t pr={};pr.frames_count=64;pr.audio_outputs=&out;pr.audio_outputs_count=1;pr.in_events=&in;
 clap_event_note_t n={};n.header={sizeof n,32,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_NOTE_ON,0};n.key=60;n.velocity=.8;n.note_id=-1;
 clap_event_param_value_t v={};v.header={sizeof v,0,CLAP_CORE_EVENT_SPACE_ID,CLAP_EVENT_PARAM_VALUE,0};v.param_id=pi.id;
 for(int k=0;k<64;k++){p->reset(p);v.value=k;current=&v.header;pa->flush(p,&in,nullptr);current=&n.header;assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);for(int i=0;i<32;i++)if(fabs(l[i])>1e-7||fabs(r[i])>1e-7){fprintf(stderr,"pre note patch %d frame %d: %g %g\n",k,i,l[i],r[i]);abort();}current=nullptr;float peak=0;for(int b=0;b<600;b++){assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);for(int i=0;i<64;i++){assert(std::isfinite(l[i])&&std::isfinite(r[i]));peak=fmaxf(peak,fabsf(l[i]));}}assert(peak>0.00001f);char name[64];pa->value_to_text(p,pi.id,k,name,sizeof name);printf("%02d %s peak %.5f\n",k,name,peak);}
 p->reset(p);assert(p->process(p,&pr)!=CLAP_PROCESS_ERROR);for(int i=0;i<64;i++)assert(l[i]==0&&r[i]==0);p->stop_processing(p);p->deactivate(p);p->destroy(p);e->deinit();dlclose(so);puts("PASS: 64 patches and reset");return 0;
}
