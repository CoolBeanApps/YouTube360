// Production SABR session ownership/cancellation with host Windows API adapters.
#include "TestSupport.h"
#include "Sabr.h"
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
typedef long LONG;typedef unsigned long DWORD;
struct CRITICAL_SECTION{std::recursive_mutex* mutex;};
void InitializeCriticalSection(CRITICAL_SECTION* c){c->mutex=new std::recursive_mutex;}
void DeleteCriticalSection(CRITICAL_SECTION* c){delete c->mutex;}
void EnterCriticalSection(CRITICAL_SECTION* c){c->mutex->lock();}
void LeaveCriticalSection(CRITICAL_SECTION* c){c->mutex->unlock();}
bool TryEnterCriticalSection(CRITICAL_SECTION* c){return c->mutex->try_lock();}
LONG InterlockedExchange(volatile LONG* p,LONG n){return __atomic_exchange_n(p,n,__ATOMIC_SEQ_CST);}
DWORD GetTickCount(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Sleep(unsigned n){std::this_thread::sleep_for(std::chrono::milliseconds(n));}
namespace JF360 {void CaptureLog(int,const char*){}}
namespace {
CRITICAL_SECTION sabrLock,segmentLock;bool initialized=false;std::string playbackStatus;
void Init(){if(!initialized){InitializeCriticalSection(&sabrLock);InitializeCriticalSection(&segmentLock);initialized=true;}}
std::vector<std::string> response;std::atomic<bool> block(false),entered(false);
class HTTP:public Transport {
 unsigned index;
public:
 volatile long* cancel;DWORD deadline;
 HTTP():index(0),cancel(0),deadline(0){}
 Reply Send(const std::string&,const std::string&,const std::string&,const std::vector<std::string>&){
  entered=true;Reply r;while(block&&(!cancel||!__atomic_load_n(cancel,__ATOMIC_SEQ_CST)))Sleep(1);
  if(cancel&&__atomic_load_n(cancel,__ATOMIC_SEQ_CST)){r.error="cancelled";return r;}
  r.status=200;r.contentType="application/vnd.yt-ump";if(index<response.size())r.body=response[index++];return r;
 }
};
}
namespace YT360Native {
void RegisterSabr(const std::string&,void*);void* OpenSabr(const std::string&);int ReadSabr(void*,void*,unsigned);void CloseSabr(void*);void AbortSabr(const std::string&);double SabrStartSeconds(const std::string&);
}
#include "../src/SabrNative.inc"
static std::string Load(const std::string& path){std::ifstream f(path.c_str(),std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());}
static SabrSession* Prime(const std::string& data){SabrConfig c;c.url="https://r1.googlevideo.com/videoplayback?sabr=1";c.ustreamer="configuration";c.videoId="jNQXAC9IVRw";c.durationMs=6000;c.video.itag=137;c.video.height=1080;c.video.width=1920;c.video.fps=30;c.audio.itag=140;SabrSession* s=new SabrSession(c);Check(s->Feed(data)&&s->Primed(),"prepare a real paired MP4 session");return s;}
int main(int argc,char** argv){
 if(argc!=2)return 2;std::string d=argv[1],first=Load(d+"/response0.ump");response.push_back(Load(d+"/response1.ump"));response.push_back(Load(d+"/response2.ump"));
 using namespace YT360Native;
 RegisterSabr("youtube360sabr://1/video",Prime(first));void* v=OpenSabr("youtube360sabr://1/video");void* a=OpenSabr("youtube360sabr://1/audio");
 Check(v&&a&&!OpenSabr("youtube360sabr://1/video")&&!OpenSabr("youtube360sabr://2/audio"),"each track opens once on a registered session");char bytes[32768];Check(ReadSabr(v,bytes,sizeof(bytes))>0&&ReadSabr(a,bytes,sizeof(bytes))>0,"both native file handles read primed media");
 RegisterSabr("youtube360sabr://2/video",Prime(first));void* next=OpenSabr("youtube360sabr://2/video");Check(next&&sabrSessions.size()==2,"preparing another video preserves the playing session");
 CloseSabr(v);Check(sabrSessions.size()==2&&ReadSabr(a,bytes,sizeof(bytes))>=0,"closing video does not destroy its open audio reader");CloseSabr(a);Check(sabrSessions.size()==1,"release retired session only after both handles close");CloseSabr(next);Check(sabrSessions.empty(),"release current session buffers after playback closes");
 SabrSession* s=Prime(first);while(s->Available(0))s->Read(0,bytes,sizeof(bytes));while(s->Available(1))s->Read(1,bytes,sizeof(bytes));
 RegisterSabr("youtube360sabr://3/video",s);v=OpenSabr("youtube360sabr://3/video");a=OpenSabr("youtube360sabr://3/audio");block=true;entered=false;std::atomic<int> result(99);std::thread read([&]{result=ReadSabr(v,bytes,sizeof(bytes));});
 auto until=std::chrono::steady_clock::now()+std::chrono::seconds(2);while(!entered&&std::chrono::steady_clock::now()<until)std::this_thread::yield();Check(entered,"exercise cancellation during an active media request");auto begin=std::chrono::steady_clock::now();AbortSabr("youtube360sabr://3/video");read.join();
 Check(result==-1&&std::chrono::steady_clock::now()-begin<std::chrono::seconds(1),"abort a blocked request without waiting for the I/O lock or full network timeout");CloseSabr(v);CloseSabr(a);block=false;
 Check(sabrSessions.empty(),"canceled playback frees both tracks and pending segment buffers");
 RegisterSabr("https://example.com/video",Prime(first));Check(sabrSessions.empty(),"discard invalid registration without retaining a session");
 std::cout<<count<<" production native SABR ownership/cancellation checks passed (host API adapters)\n";
}
