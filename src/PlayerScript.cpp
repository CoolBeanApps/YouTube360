#include "PlayerScript.h"
#include "PlayerSource.h"
#include "duktape.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
namespace {
struct Limits {size_t used,peak,maximum;unsigned at,milliseconds;YT360::DukScript::Ticks ticks;Limits():used(0),peak(0),maximum(128*1024*1024),at(0),milliseconds(0),ticks(0){}};
unsigned ClockTicks(){return (unsigned)((double)std::clock()*1000/CLOCKS_PER_SEC);}
void* Allocate(void* state,duk_size_t bytes){
 if(!bytes)return 0;Limits* l=(Limits*)state;if(bytes>l->maximum-l->used)return 0;
 size_t* p=(size_t*)std::malloc(bytes+2*sizeof(size_t));if(!p)return 0;p[0]=bytes;l->used+=bytes;if(l->used>l->peak)l->peak=l->used;return p+2;
}
void Release(void* state,void* memory){if(!memory)return;size_t* p=(size_t*)memory-2;((Limits*)state)->used-=p[0];std::free(p);}
void* Resize(void* state,void* memory,duk_size_t bytes){
 if(!memory)return Allocate(state,bytes);if(!bytes){Release(state,memory);return 0;}
 Limits* l=(Limits*)state;size_t* old=(size_t*)memory-2;size_t before=old[0];if(bytes>l->maximum-(l->used-before))return 0;
 size_t* p=(size_t*)std::realloc(old,bytes+2*sizeof(size_t));if(!p)return 0;p[0]=bytes;l->used=l->used-before+bytes;if(l->used>l->peak)l->peak=l->used;return p+2;
}
std::string ReadAsset(const std::string& path){FILE* f=std::fopen(path.c_str(),"rb");if(!f)return "";std::fseek(f,0,SEEK_END);long size=std::ftell(f);if(size<=0||size>2097152){std::fclose(f);return "";}std::rewind(f);std::string s((size_t)size,'\0');size_t got=std::fread(&s[0],1,s.size(),f);std::fclose(f);return got==s.size()?s:"";}
bool Failure(duk_context* d,std::string& error){error="Player JavaScript: "+std::string(duk_safe_to_string(d,-1)).substr(0,220);duk_pop(d);return false;}
}
extern "C" int yt360_script_timeout(void* state){Limits* l=(Limits*)state;return l&&l->milliseconds&&l->ticks()-l->at>l->milliseconds;}
namespace YT360 {
DukScript::DukScript(const std::string& path,Ticks ticks):m_context(0),m_limits(new Limits()),m_directory(path),m_ticks(ticks?ticks:ClockTicks),m_peak(0){((Limits*)m_limits)->ticks=m_ticks;}
DukScript::~DukScript(){Reset();delete (Limits*)m_limits;}
void DukScript::Budget(unsigned ms){Limits* l=(Limits*)m_limits;l->at=m_ticks();l->milliseconds=ms;}
void DukScript::Reset(){if(m_context){duk_destroy_heap((duk_context*)m_context);m_context=0;}Limits* l=(Limits*)m_limits;if(l->peak>m_peak)m_peak=l->peak;l->used=l->peak=0;}
size_t DukScript::PeakBytes() const{size_t current=((Limits*)m_limits)->peak;return current>m_peak?current:m_peak;}
bool DukScript::Eval(const std::string& source,std::string& error){duk_context* d=(duk_context*)m_context;if(duk_peval_lstring(d,source.data(),source.size()))return Failure(d,error);duk_pop(d);return true;}
bool DukScript::Initialize(std::string& error){
 Reset();Budget(15000);m_context=duk_create_heap(Allocate,Resize,Release,m_limits,0);if(!m_context){error="Not enough memory for the stream decoder.";return false;}
 const char* names[]={"polyfills.js"};int count=1;
 for(int n=0;n<count;n++){std::string code=ReadAsset(m_directory+names[n]);if(code.empty()){error="The stream decoder helper files are missing. Install the whole app folder.";Reset();return false;}if(!Eval(code,error)){Reset();return false;}}
 return true;
}
bool DukScript::Prepare(const std::string& source,std::string& prepared,std::string& error){Reset();return PreparePlayerSource(source,prepared,error);}

bool DukScript::Load(const std::string& prepared,std::string& error){if(prepared.empty()||prepared.size()>4194304){error="Invalid player decoder cache.";return false;}if(!Initialize(error))return false;Budget(15000);return Eval(prepared,error);}
bool DukScript::Decode(const std::string& sig,const std::string& n,std::string& signatureOut,std::string& nOut,std::string& error){
 signatureOut.clear();nOut.clear();if(!m_context||sig.size()>8192||n.size()>8192){error="The player decoder is not ready.";return false;}
 Budget(3000);duk_context* d=(duk_context*)m_context;duk_get_global_string(d,"_yt360_result");if(!duk_is_object(d,-1)){duk_pop(d);error="The player decoder has no stream transform.";return false;}duk_get_prop_string(d,-1,"decode");duk_remove(d,-2);duk_push_lstring(d,sig.data(),sig.size());duk_push_lstring(d,n.data(),n.size());if(duk_pcall(d,2))return Failure(d,error);
 if(!duk_is_object(d,-1)){duk_pop(d);error="The player transform returned no result.";return false;}
 duk_get_prop_string(d,-1,"sig");if(duk_is_string(d,-1))signatureOut=duk_get_string(d,-1);duk_pop(d);duk_get_prop_string(d,-1,"n");if(duk_is_string(d,-1))nOut=duk_get_string(d,-1);duk_pop_2(d);
 if((!sig.empty()&&signatureOut.empty())||(!n.empty()&&nOut.empty())||signatureOut.size()>8192||nOut.size()>8192||signatureOut.find_first_of("\r\n")!=std::string::npos||nOut.find_first_of("\r\n")!=std::string::npos){error="YouTube returned an unsupported stream transform.";return false;}return true;
}
}
