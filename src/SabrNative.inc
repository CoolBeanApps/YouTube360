// Per-playback native streams. HTTPS runs on the player read thread, independently
// of the catalog/account lock. No listening socket, proxy, or disk media cache.
namespace {
struct NativeSabr {
 YT360::SabrSession* core;CRITICAL_SECTION io;HTTP network;volatile long cancel;
 unsigned refs,opened;bool current,reported;
 NativeSabr(YT360::SabrSession* s):core(s),cancel(0),refs(0),opened(0),current(true),reported(false){InitializeCriticalSection(&io);network.cancel=&cancel;}
 ~NativeSabr(){delete core;DeleteCriticalSection(&io);}
};
struct SabrReader {NativeSabr* stream;int side;SabrReader(NativeSabr* s,int n):stream(s),side(n){}};
std::map<unsigned,NativeSabr*> sabrSessions;
}
namespace YT360Native {
void RegisterSabr(const std::string& address,void* session){
 Init();YT360::SabrSession* ready=(YT360::SabrSession*)session;unsigned serial=0;
 if(ready&&!YT360::SabrAddress(address,&serial)){delete ready;ready=0;}
 EnterCriticalSection(&sabrLock);
 for(std::map<unsigned,NativeSabr*>::iterator i=sabrSessions.begin();i!=sabrSessions.end();){i->second->current=false;if(i->second->refs==0){delete i->second;sabrSessions.erase(i++);}else ++i;}
 if(ready){if(sabrSessions.find(serial)!=sabrSessions.end())delete ready;else sabrSessions[serial]=new NativeSabr(ready);}
 LeaveCriticalSection(&sabrLock);
}
void* OpenSabr(const std::string& address){
 Init();unsigned serial;int side;if(!YT360::SabrAddress(address,&serial,&side))return 0;SabrReader* reader=0;
 EnterCriticalSection(&sabrLock);std::map<unsigned,NativeSabr*>::iterator i=sabrSessions.find(serial);
 if(i!=sabrSessions.end()&&!i->second->cancel&&!(i->second->opened&(1u<<side))){NativeSabr* s=i->second;s->refs++;s->opened|=1u<<side;reader=new SabrReader(s,side);}
 LeaveCriticalSection(&sabrLock);return reader;
}
int ReadSabr(void* handle,void* buffer,unsigned bytes){
 SabrReader* reader=(SabrReader*)handle;if(!reader||!buffer||!bytes)return -1;NativeSabr* s=reader->stream;
 DWORD until=GetTickCount()+30000;while(!TryEnterCriticalSection(&s->io)){if(s->cancel||(LONG)(until-GetTickCount())<=0)return -1;Sleep(5);}
 int result=-1;try{
  for(int n=0;n<4&&!s->cancel;n++){
   if(s->core->Failed())break;
   if(s->core->Available(reader->side)){result=s->core->Read(reader->side,buffer,(std::min)(bytes,1024u*1024u));break;}
   if(s->core->Ended(reader->side)){result=0;break;}
   s->network.deadline=until;if(!s->core->Fetch(s->network))break;
  }
  if(result<0&&!s->cancel&&!s->reported){s->reported=true;std::string why=s->core->Error();if(why.empty())why="No selected SABR track data became available.";JF360::CaptureLog(4,("SABR playback stopped: "+why).c_str());EnterCriticalSection(&segmentLock);playbackStatus+="; SABR stopped: "+why;LeaveCriticalSection(&segmentLock);}
 }catch(...){result=-1;InterlockedExchange(&s->cancel,1);JF360::CaptureLog(4,"SABR playback failed while reading media.");}
 LeaveCriticalSection(&s->io);return result;
}
void CloseSabr(void* handle){
 SabrReader* reader=(SabrReader*)handle;if(!reader)return;EnterCriticalSection(&sabrLock);NativeSabr* s=reader->stream;
 if(s->refs)s->refs--;if(s->refs==0){for(std::map<unsigned,NativeSabr*>::iterator i=sabrSessions.begin();i!=sabrSessions.end();++i)if(i->second==s){sabrSessions.erase(i);break;}InterlockedExchange(&s->cancel,1);delete s;}
 LeaveCriticalSection(&sabrLock);delete reader;
}
void AbortSabr(const std::string& address){if(!initialized)return;unsigned serial;if(!YT360::SabrAddress(address,&serial))return;EnterCriticalSection(&sabrLock);std::map<unsigned,NativeSabr*>::iterator i=sabrSessions.find(serial);if(i!=sabrSessions.end())InterlockedExchange(&i->second->cancel,1);LeaveCriticalSection(&sabrLock);}
double SabrStartSeconds(const std::string& address){if(!initialized)return 0;unsigned serial;if(!YT360::SabrAddress(address,&serial))return 0;double start=0;EnterCriticalSection(&sabrLock);std::map<unsigned,NativeSabr*>::iterator i=sabrSessions.find(serial);if(i!=sabrSessions.end())start=i->second->core->StartMs()/1000.0;LeaveCriticalSection(&sabrLock);return start;}
}
