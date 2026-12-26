/* GAIAXXL CLAP port for SP-16, modified 2026-12-26.
 * Original copyright 2026 L'Cronx (sunskiefer); this adapter GPL-3.0-or-later.
 * No MPC or Roland artwork. See LICENSE and src/korg/LICENSE-logue-sdk. */
#include <clap/entry.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/ext/tail.h>
#include <stdatomic.h>
#include <stdbool.h>
#include "src/engine.c"
#include "clap_params.h"
#define COUNT (sizeof order / sizeof order[0])

static const char *const features[]={CLAP_PLUGIN_FEATURE_INSTRUMENT,CLAP_PLUGIN_FEATURE_SYNTHESIZER,CLAP_PLUGIN_FEATURE_STEREO,NULL};
static const clap_plugin_descriptor_t descriptor={CLAP_VERSION_INIT,"org.gaiaxxl.sp16","GAIAXXL","L'Cronx","https://github.com/sunskiefer/GAIAXXL","","","0.1.0-sp16","Three-tone virtual analog, GPLv3+",features};
typedef struct {
  clap_plugin_t plugin;
  const clap_host_t *host;
  Inst *dsp;
  _Atomic float values[P_COUNT];
  atomic_bool rescan;
  uint32_t tail_remaining;
} Port;
static Port *self(const clap_plugin_t *p){return p->plugin_data;}
static Gaia *core(Port *s){return &s->dsp->g;}
static void publish(Port *s){for(int i=0;i<P_COUNT;i++)atomic_store(&s->values[i],core(s)->v[i]);}
static void refresh(Port *s){publish(s);if(!atomic_exchange(&s->rescan,true)&&s->host->request_callback)s->host->request_callback(s->host);}
static void kill(Port *s){gaia_all_off(core(s),1);fx_clear(core(s)->fx);core(s)->sustain=0;s->tail_remaining=0;}
static bool exposed(clap_id id){return id<P_COUNT&&id!=P_PATCH_PREV&&id!=P_PATCH_NEXT&&id!=P_PATCH_NAME&&id!=P_OCT_DN&&id!=P_OCT_UP;}
static void set(Port *s,clap_id id,double value){
  if(!exposed(id)||!isfinite(value))return;
  Gaia *g=core(s);
  float v=roundf(clampf((float)value,PDEF[id].min,PDEF[id].max));
  if(id==P_PATCH){
    gaia_all_off(g,1);fx_clear(g->fx);g->v[id]=v;patch_load(g,(int)v);refresh(s);
  }else if(id==P_RND_GO){
    if(v>.5f){gaia_all_off(g,1);fx_clear(g->fx);random_patch(g,(int)g->v[P_RND_TYPE],g->v[P_RND_AMT]/100.f);refresh(s);}
  }else {
    g->v[id]=v;
    if(PDEF[id].kind==PK_PATCH)g->dirty=1;
    if(id==P_ARP_ON){gaia_all_off(g,0);arp_reset(g);}
    if(id==P_MONO||id==P_OCTAVE)gaia_all_off(g,0);
    atomic_store(&s->values[id],v);
  }
  g->rev++;
}
static void transport(Port *s,const clap_event_transport_t *t){
  if(!t)return;
  Gaia *g=core(s);
  if((t->flags&CLAP_TRANSPORT_HAS_TEMPO)&&isfinite(t->tempo)&&t->tempo>20&&t->tempo<1000)g->tempo=t->tempo;
  g->hostPlaying=(t->flags&CLAP_TRANSPORT_IS_PLAYING)&&(t->flags&CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
  if(g->hostPlaying)g->hostPpq=(double)t->song_pos_beats/(double)CLAP_BEATTIME_FACTOR;
}
static void event(Port *s,const clap_event_header_t *e){
 if(!e||e->space_id!=CLAP_CORE_EVENT_SPACE_ID)return;
 Gaia *g=core(s);
 switch(e->type){
 case CLAP_EVENT_NOTE_ON: case CLAP_EVENT_NOTE_OFF: case CLAP_EVENT_NOTE_CHOKE:{
  if(e->size<sizeof(clap_event_note_t))break;
  const clap_event_note_t *n=(const clap_event_note_t*)e;
  if(e->type==CLAP_EVENT_NOTE_ON&&n->key>=0&&n->key<=127)gaia_note_on(g,n->key,(int)fmax(1,fmin(127,round(n->velocity*127))));
  else if(e->type==CLAP_EVENT_NOTE_CHOKE){if(n->key<0)kill(s);else gaia_note_off(g,n->key);}
  else if(e->type==CLAP_EVENT_NOTE_OFF){if(n->key<0)gaia_all_off(g,0);else gaia_note_off(g,n->key);}
  break;}
 case CLAP_EVENT_MIDI:{
  if(e->size<sizeof(clap_event_midi_t))break;
  const clap_event_midi_t *m=(const clap_event_midi_t*)e;
  if((m->data[0]&0xf0)==0xb0&&m->data[1]==120)kill(s);else midi(s->dsp,m->data,3);break;}
 case CLAP_EVENT_PARAM_VALUE:{if(e->size<sizeof(clap_event_param_value_t))break;const clap_event_param_value_t *v=(const clap_event_param_value_t*)e;set(s,v->param_id,v->value);break;}
 case CLAP_EVENT_TRANSPORT:if(e->size>=sizeof(clap_event_transport_t))transport(s,(const clap_event_transport_t*)e);break;
 default:break;
 }
}
static uint32_t param_count(const clap_plugin_t *p){(void)p;return COUNT;}
static bool param_info(const clap_plugin_t *p,uint32_t index,clap_param_info_t *info){
 (void)p;if(index>=COUNT)return false;
 clap_id id=order[index];const ParamDef *d=&PDEF[id];memset(info,0,sizeof *info);
 info->id=id;info->flags=CLAP_PARAM_IS_STEPPED|CLAP_PARAM_IS_AUTOMATABLE;
 if(d->nopts||id==P_PATCH)info->flags|=CLAP_PARAM_IS_ENUM;
 info->min_value=d->min;info->max_value=d->max;info->default_value=d->def;
 snprintf(info->name,sizeof info->name,"%s",names[id]);
 if(id<P_LEVEL)snprintf(info->module,sizeof info->module,"Tone %u",id/TONE_PARAMS+1);
 else if(id>=P_DIST_TYPE&&id<P_ARP_ON)snprintf(info->module,sizeof info->module,"Effects");
 else if(id>=P_ARP_ON&&id<P_PATCH)snprintf(info->module,sizeof info->module,"Arpeggiator");
 else snprintf(info->module,sizeof info->module,"Common");
 return true;
}
static bool param_value(const clap_plugin_t *p,clap_id id,double *v){if(!exposed(id))return false;*v=atomic_load(&self(p)->values[id]);return true;}
static bool param_text(const clap_plugin_t *p,clap_id id,double v,char *out,uint32_t size){
 (void)p;if(!exposed(id)||!isfinite(v)||!size)return false;
 int n=(int)round(clampf((float)v,PDEF[id].min,PDEF[id].max));
 if(id==P_PATCH)snprintf(out,size,"%s",patch_name(n));
 else if(id==P_RND_GO)snprintf(out,size,"%s",n?"GO":"READY");
 else if(options[id]&&n>=0&&n<PDEF[id].nopts)snprintf(out,size,"%s",options[id][n]);
 else snprintf(out,size,"%d",n);
 return true;
}
static void param_flush(const clap_plugin_t *p,const clap_input_events_t *in,const clap_output_events_t *out){
 (void)out;if(in)for(uint32_t i=0;i<in->size(in);i++)event(self(p),in->get(in,i));
}
static const clap_plugin_params_t params={param_count,param_info,param_value,param_text,NULL,param_flush};
static uint32_t audio_count(const clap_plugin_t *p,bool in){(void)p;return in?0:1;}
static bool audio_get(const clap_plugin_t *p,uint32_t i,bool in,clap_audio_port_info_t *info){
 (void)p;if(i||in)return false;memset(info,0,sizeof *info);info->id=0;snprintf(info->name,sizeof info->name,"Stereo");info->flags=CLAP_AUDIO_PORT_IS_MAIN;info->channel_count=2;info->port_type=CLAP_PORT_STEREO;info->in_place_pair=CLAP_INVALID_ID;return true;
}
static const clap_plugin_audio_ports_t audio={audio_count,audio_get};
static uint32_t note_count(const clap_plugin_t *p,bool in){(void)p;return in?1:0;}
static bool note_get(const clap_plugin_t *p,uint32_t i,bool in,clap_note_port_info_t *info){
 (void)p;if(i||!in)return false;memset(info,0,sizeof *info);info->id=0;info->supported_dialects=CLAP_NOTE_DIALECT_CLAP|CLAP_NOTE_DIALECT_MIDI;info->preferred_dialect=CLAP_NOTE_DIALECT_MIDI;snprintf(info->name,sizeof info->name,"Notes");return true;
}
static const clap_plugin_note_ports_t notes={note_count,note_get};
static bool write_all(const clap_ostream_t *s,const void *ptr,size_t n){const char *c=ptr;while(n){int64_t a=s->write(s,c,n);if(a<=0||(uint64_t)a>n)return false;c+=a;n-=a;}return true;}
static bool read_all(const clap_istream_t *s,void *ptr,size_t n){char *c=ptr;while(n){int64_t a=s->read(s,c,n);if(a<=0||(uint64_t)a>n)return false;c+=a;n-=a;}return true;}
static bool state_save(const clap_plugin_t *p,const clap_ostream_t *st){
 uint32_t head[2]={0x31414947,P_COUNT};float vals[P_COUNT];for(int i=0;i<P_COUNT;i++)vals[i]=atomic_load(&self(p)->values[i]);return write_all(st,head,sizeof head)&&write_all(st,vals,sizeof vals);
}
static bool state_load(const clap_plugin_t *p,const clap_istream_t *st){
 uint32_t head[2];float vals[P_COUNT];if(!read_all(st,head,sizeof head)||head[0]!=0x31414947||head[1]!=P_COUNT||!read_all(st,vals,sizeof vals))return false;
 for(int i=0;i<P_COUNT;i++){if(!isfinite(vals[i]))return false;vals[i]=roundf(clampf(vals[i],PDEF[i].min,PDEF[i].max));}
 Port *s=self(p);Gaia *g=core(s);kill(s);patch_load(g,(int)vals[P_PATCH]);for(int i=0;i<P_COUNT;i++)if(PDEF[i].kind==PK_PATCH||PDEF[i].kind==PK_UI)g->v[i]=vals[i];g->dirty=1;refresh(s);return true;
}
static const clap_plugin_state_t state={state_save,state_load};
static uint32_t tail_time(const clap_plugin_t *p){(void)p;return 44100u*30;}
static const clap_plugin_tail_t tail={tail_time};
static void render_segment(Port *s,float *l,float *r,uint32_t n){
 const unsigned old=fz_on();Gaia *g=core(s);
 while(n){int k=n>128?128:(int)n;gaia_render(g,l,r,k);fx_process(g->fx,g,l,r,k);float lvl=g->v[P_LEVEL]/127.f;lvl=lvl*lvl*.42f;
  for(int i=0;i<k;i++){float a=l[i]*lvl,b=r[i]*lvl;l[i]=a>.7f?.7f+.3f*tanhf((a-.7f)/.3f):a<-.7f?-.7f+.3f*tanhf((a+.7f)/.3f):a;r[i]=b>.7f?.7f+.3f*tanhf((b-.7f)/.3f):b<-.7f?-.7f+.3f*tanhf((b+.7f)/.3f):b;}
  l+=k;r+=k;n-=k;
 }fz_off(old);
}
static clap_process_status process(const clap_plugin_t *p,const clap_process_t *pr){
 if(!pr->audio_outputs_count||pr->audio_outputs[0].channel_count!=2||!pr->audio_outputs[0].data32)return CLAP_PROCESS_ERROR;
 Port *s=self(p);Gaia *g=core(s);float *l=pr->audio_outputs[0].data32[0],*r=pr->audio_outputs[0].data32[1];uint32_t pos=0;const clap_input_events_t *in=pr->in_events;
 transport(s,pr->transport);
 if(in)for(uint32_t i=0;i<in->size(in);i++){const clap_event_header_t *e=in->get(in,i);if(!e)continue;uint32_t at=e->time>pr->frames_count?pr->frames_count:e->time;if(at>pos){render_segment(s,l+pos,r+pos,at-pos);pos=at;}event(s,e);}
 if(pos<pr->frames_count)render_segment(s,l+pos,r+pos,pr->frames_count-pos);
 for(int i=0;i<NVOICES;i++)if(g->voice[i].active){s->tail_remaining=44100u*30;return CLAP_PROCESS_CONTINUE;}
 if(g->v[P_ARP_ON]>.5f&&(g->arp.n||g->arp.nl)){s->tail_remaining=44100u*30;return CLAP_PROCESS_CONTINUE;}
 if(s->tail_remaining>pr->frames_count&&g->v[P_FX_ON]>.5f){s->tail_remaining-=pr->frames_count;return CLAP_PROCESS_TAIL;}
 s->tail_remaining=0;return CLAP_PROCESS_SLEEP;
}
static bool init(const clap_plugin_t *p){Port *s=self(p);s->dsp=create(NULL);if(!s->dsp)return false;publish(s);return true;}
static void cleanup(const clap_plugin_t *p){Port *s=self(p);if(s->dsp)destroy(s->dsp);free(s);}
static bool activate(const clap_plugin_t *p,double sr,uint32_t min,uint32_t max){(void)min;(void)max;if(fabs(sr-44100)>.1)return false;kill(self(p));return true;}
static void noop(const clap_plugin_t *p){(void)p;}
static bool start(const clap_plugin_t *p){(void)p;return true;}
static void reset(const clap_plugin_t *p){kill(self(p));}
static const void *extension(const clap_plugin_t *p,const char *id){(void)p;if(!strcmp(id,CLAP_EXT_PARAMS))return &params;if(!strcmp(id,CLAP_EXT_AUDIO_PORTS))return &audio;if(!strcmp(id,CLAP_EXT_NOTE_PORTS))return &notes;if(!strcmp(id,CLAP_EXT_STATE))return &state;if(!strcmp(id,CLAP_EXT_TAIL))return &tail;return NULL;}
static void main_thread(const clap_plugin_t *p){Port *s=self(p);if(atomic_exchange(&s->rescan,false)&&s->host->get_extension){const clap_host_params_t *h=s->host->get_extension(s->host,CLAP_EXT_PARAMS);if(h)h->rescan(s->host,CLAP_PARAM_RESCAN_VALUES);}}
static const clap_plugin_t *factory_create(const clap_plugin_factory_t *f,const clap_host_t *h,const char *id){
 (void)f;if(strcmp(id,descriptor.id)||!clap_version_is_compatible(h->clap_version))return NULL;Port *s=calloc(1,sizeof *s);if(!s)return NULL;s->host=h;
 for(int i=0;i<P_COUNT;i++)atomic_init(&s->values[i],0);atomic_init(&s->rescan,false);
 s->plugin=(clap_plugin_t){&descriptor,s,init,cleanup,activate,noop,start,noop,reset,process,extension,main_thread};return &s->plugin;
}
static uint32_t factory_count(const clap_plugin_factory_t *f){(void)f;return 1;}
static const clap_plugin_descriptor_t *factory_desc(const clap_plugin_factory_t *f,uint32_t i){(void)f;return i?NULL:&descriptor;}
static const clap_plugin_factory_t factory={factory_count,factory_desc,factory_create};
static bool entry_init(const char *p){(void)p;return true;}
static void entry_deinit(void){}
static const void *get_factory(const char *id){return strcmp(id,CLAP_PLUGIN_FACTORY_ID)?NULL:&factory;}
CLAP_EXPORT const clap_plugin_entry_t clap_entry={CLAP_VERSION_INIT,entry_init,entry_deinit,get_factory};
