// Minimal host adapter for the MIT Randomizer DSP; replaces VST2 framework.
// Param mapping follows MIT inMusic SDK semantics, using fixed-size storage.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define MPC_FOURCC(a,b,c,d) ((uint32_t)(a)<<24|(uint32_t)(b)<<16|(uint32_t)(c)<<8|(uint32_t)(d))
namespace mpc {
template<class T> inline T clamp(T v,T lo,T hi){return v<lo?lo:v>hi?hi:v;}
struct Text {
 char b[80]{};
 Text()=default; Text(const char* s){if(s)std::snprintf(b,sizeof b,"%s",s);}
 const char* c_str()const{return b;}
 Text operator+(const char* s)const{Text t;std::snprintf(t.b,sizeof t.b,"%s%s",b,s);return t;}
 Text operator+(const Text& s)const{return *this+s.b;}
 friend Text operator+(const char* a,const Text& b){return Text(a)+b;}
};
inline Text number(int i){Text t;std::snprintf(t.b,sizeof t.b,"%d",i);return t;}
struct Choices {
 const char* a[40]{}; int n=0;
 void push_back(const char* s){if(n<40)a[n++]=s;}
 int size()const{return n;}
 const char* operator[](int i)const{return a[i];}
};
struct Param {
 enum class Kind{Float,Int,Bool,Choice};
 Kind kind=Kind::Float;
 Text id,name,unit;
 float min=0,max=1,def=0,skew=1;
 bool logarithmic=false,automatable=true;
 int decimals=2;
 Choices choices;
 float toPlain(float norm)const{
  norm=clamp(norm,0.f,1.f);
  if(kind==Kind::Bool)return norm>=.5f?1.f:0.f;
  if(kind==Kind::Int||kind==Kind::Choice)return std::round(min+norm*(max-min));
  if(logarithmic&&min>0&&max>0)return min*std::pow(max/min,norm);
  if(skew!=1)return min+(max-min)*std::pow(norm,1.f/skew);
  return min+(max-min)*norm;
 }
 float toNormalised(float plain)const{
  if(kind==Kind::Bool)return plain>=.5f?1.f:0.f;
  if(max==min)return 0;
  plain=clamp(plain,min,max);
  if(kind==Kind::Float&&logarithmic&&min>0&&max>0)return clamp(std::log(plain/min)/std::log(max/min),0.f,1.f);
  float lin=(plain-min)/(max-min);
  if(kind==Kind::Float&&skew!=1)return clamp(std::pow(lin,skew),0.f,1.f);
  return clamp(lin,0.f,1.f);
 }
};
inline Param floatParam(const char* id,const char* name,float min,float max,float def,const char* unit="",int decimals=2,float skew=1){Param p;p.id=id;p.name=name;p.unit=unit;p.min=min;p.max=max;p.def=def;p.decimals=decimals;p.skew=skew;return p;}
inline Param intParam(const char* id,const char* name,int min,int max,int def){auto p=floatParam(id,name,min,max,def,"",0);p.kind=Param::Kind::Int;return p;}
inline Param boolParam(const char* id,const char* name,bool def){auto p=intParam(id,name,0,1,def);p.kind=Param::Kind::Bool;return p;}
inline Param logParam(const char* id,const char* name,float lo,float hi,float d,const char* u="",int dec=1){auto p=floatParam(id,name,lo,hi,d,u,dec);p.logarithmic=true;return p;}
inline Param choiceParam(const char* id,const char* name,Choices ch,int d=0){auto p=intParam(id,name,0,ch.n?ch.n-1:0,d);p.kind=Param::Kind::Choice;p.choices=ch;return p;}
struct MidiEvent{
 int sampleOffset=0;uint8_t data[3]{};uint8_t size=3;
 uint8_t status()const{return data[0]&0xf0;}
 bool isNoteOn()const{return status()==0x90&&data[2]!=0;}
 bool isNoteOff()const{return status()==0x80||(status()==0x90&&data[2]==0);}
 bool isController()const{return status()==0xb0;}
 bool isPitchBend()const{return status()==0xe0;}
 bool isAftertouch()const{return status()==0xd0;}
 bool isAllNotesOff()const{return isController()&&(data[1]==120||data[1]==123);}
 int note()const{return data[1];}int velocity()const{return data[2];}
 int controller()const{return data[1];}int controllerValue()const{return data[2];}
 int pitchBend()const{return (data[1]|(data[2]<<7))-8192;}
};
struct Transport{bool playing=false,tempoValid=false,ppqValid=false;double bpm=120,ppqPos=0;};
struct ProcessContext{int numFrames=0,numOutputs=2,numMidiEvents=0;float* const* outputs=nullptr;const MidiEvent* midi=nullptr;Transport transport;};
struct PluginInfo{const char* name="";const char* vendor="";uint32_t uniqueId=0;int version=0;bool isInstrument=false;int numInputs=0,numOutputs=2,tailSamples=0;};
class Plugin {
 Param defs_[256]; std::atomic<float> vals_[256];int n_=0;
public:
 std::atomic<bool> changed{false};
 Plugin(PluginInfo){for(auto& x:vals_)x.store(0.f);}
 virtual void prepare(double,int){};virtual void reset(){};virtual void process(ProcessContext&){};
 virtual bool formatValue(int,float,Text&){return false;}
 void addParam(const Param& p){if(n_>=256)return;defs_[n_]=p;vals_[n_].store(p.def);++n_;}
 int numParams()const{return n_;}
 const Param& param(int i)const{return defs_[i];}
 float get(int i)const{return vals_[i].load(std::memory_order_relaxed);}
 int getInt(int i)const{return (int)std::lround(get(i));}bool getBool(int i)const{return get(i)>=.5f;}
 void set(int i,float v){if(i<0||i>=n_||!std::isfinite(v))return;const auto& p=defs_[i];v=clamp(v,p.min,p.max);if(p.kind!=Param::Kind::Float)v=std::round(v);vals_[i].store(v,std::memory_order_relaxed);}
 void notifyHostParameterChanged(int){changed.store(true,std::memory_order_relaxed);}
 void requestDisplayUpdate(){changed.store(true,std::memory_order_relaxed);}
};
}
