// Native Xbox integration. No listening socket, proxy server, or bridge.
#include <xtl.h>
#include <winsockx.h>
#define CURL CURL_HANDLE
#include <curl/curl.h>
#undef CURL
#include "YouTubeNative.h"
#include "YouTubeClient.h"
#include "Sabr.h"
#include "LoginQR.h"
#include "SponsorMonitor.h"
#include "PlayerScript.h"
#include "jellyfin360/JellyfinUI.h"
#include "filesystem/CurlSessionPool.h"
#include "guilib/tinyxml/tinyxml.h"
#include "guilib/dialogs/GUIDialogKeyboard.h"
#include "guilib/dialogs/GUIDialogSelect.h"
#include "guilib/dialogs/GUIDialogFileBrowser.h"
#include "filesystem/File.h"
#include "MediaManager.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/windows/GUIWindowHome.h"
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <cstring>
#include <vector>
#include <algorithm>
extern "C" int xbmc_curl_sockopt_cb(void*,curl_socket_t,curlsocktype);
namespace {
CRITICAL_SECTION clientLock,segmentLock,sabrLock;
bool initialized=false;
std::vector<YT360::Segment> segments;
std::string currentVideo,mediaAgent,playbackStatus;
YT360::SkipState skipState;YT360::SponsorMonitor sponsorMonitor;std::string sponsorStatus="No video loaded";DWORD sponsorToastUntil=0;
struct Buffer {std::string bytes;volatile long* cancel;DWORD deadline;size_t limit;bool truncated;Buffer():cancel(0),deadline(0),limit(4194304),truncated(false){};};
size_t Receive(char* data,size_t a,size_t b,void* context){
 Buffer* out=(Buffer*)context;if(a&&b>out->limit/a)return 0;size_t n=a*b,room=out->limit-out->bytes.size();
 if(n>room){out->bytes.append(data,room);out->truncated=true;return 0;}out->bytes.append(data,n);return n;
}
int Progress(void* data,double,double,double,double){Buffer* b=(Buffer*)data;return (b->cancel&&*b->cancel)||(LONG)(GetTickCount()-b->deadline)>=0?1:0;}
class HTTP:public YT360::Transport {
public:volatile long* cancel;DWORD deadline;HTTP():cancel(0),deadline(0){}
 bool Wait(unsigned ms){DWORD until=GetTickCount()+(std::min)(5000u,ms);while((LONG)(until-GetTickCount())>0){if((cancel&&*cancel)||(LONG)(deadline-GetTickCount())<=0)return false;Sleep(10);}return true;}
 void Trace(const std::string& line){JF360::CaptureLog(2,line.c_str());}
 YT360::Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& headers){
  YT360::Reply r;
  if(cancel&&*cancel){r.error="Request cancelled.";return r;}
  long remaining=(LONG)(deadline-GetTickCount());remaining=(std::min)(remaining,(url.find("https://sponsor.ajay.app/")==0||url.find("https://returnyoutubedislikeapi.com/")==0)?5000L:25000L);if(remaining<=0){r.error="The request timed out. Press Start to retry.";return r;}
  if(url.compare(0,8,"https://")||url.find_first_of("\r\n")!=std::string::npos){r.error="Only HTTPS connections are supported.";return r;}
  CURL_HANDLE* easy=g_curlSessionPool.CreateIndependent();if(!easy){r.error="Could not create the HTTPS connection.";return r;}
  Buffer buffer;buffer.cancel=cancel;buffer.deadline=deadline;struct curl_slist* list=NULL;bool probe=false;char curlError[CURL_ERROR_SIZE]={0};
  for(size_t i=0;i<headers.size();i++)if(headers[i]=="Range: bytes=0-1023"&&YT360::MediaURL(url))probe=true;
  for(size_t i=0;i<headers.size();i++)if(headers[i]=="Accept: application/vnd.yt-ump"&&YT360::MediaURL(url))buffer.limit=16*1024*1024;
  if(probe)buffer.limit=1024;
  for(size_t i=0;i<headers.size();i++)list=curl_slist_append(list,headers[i].c_str());
  curl_easy_setopt(easy,CURLOPT_URL,url.c_str());curl_easy_setopt(easy,CURLOPT_PROTOCOLS,(long)CURLPROTO_HTTPS);
  curl_easy_setopt(easy,CURLOPT_ERRORBUFFER,curlError);
  curl_easy_setopt(easy,CURLOPT_SSLVERSION,(long)CURL_SSLVERSION_TLSv1_2);
  curl_easy_setopt(easy,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(easy,CURLOPT_CONNECTTIMEOUT_MS,(std::min)(8000L,remaining));curl_easy_setopt(easy,CURLOPT_TIMEOUT_MS,remaining);
  curl_easy_setopt(easy,CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(easy,CURLOPT_SSL_VERIFYHOST,2L);curl_easy_setopt(easy,CURLOPT_CAINFO,"D:\\youtube360-cacert.pem");
  curl_easy_setopt(easy,CURLOPT_USERAGENT,"YouTube360/0.7.0 (native Xbox 360; experimental)");
  curl_easy_setopt(easy,CURLOPT_HTTPHEADER,list);curl_easy_setopt(easy,CURLOPT_NOSIGNAL,1L);
  curl_easy_setopt(easy,CURLOPT_WRITEFUNCTION,Receive);curl_easy_setopt(easy,CURLOPT_WRITEDATA,&buffer);
  curl_easy_setopt(easy,CURLOPT_NOPROGRESS,0L);curl_easy_setopt(easy,CURLOPT_PROGRESSFUNCTION,Progress);curl_easy_setopt(easy,CURLOPT_PROGRESSDATA,&buffer);
  curl_easy_setopt(easy,CURLOPT_SOCKOPTFUNCTION,xbmc_curl_sockopt_cb);
  curl_easy_setopt(easy,CURLOPT_ACCEPT_ENCODING,"");
  if(method=="DELETE")curl_easy_setopt(easy,CURLOPT_CUSTOMREQUEST,"DELETE");
  if(method=="POST"){curl_easy_setopt(easy,CURLOPT_POST,1L);curl_easy_setopt(easy,CURLOPT_POSTFIELDS,body.c_str());curl_easy_setopt(easy,CURLOPT_POSTFIELDSIZE,(long)body.size());}
  DWORD started=GetTickCount();CURLcode code=curl_easy_perform(easy);long status=0;curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&status);r.status=(int)status;
  char* type=NULL;curl_easy_getinfo(easy,CURLINFO_CONTENT_TYPE,&type);if(type)r.contentType=type;
  if(code==CURLE_ABORTED_BY_CALLBACK)r.error=cancel&&*cancel?"Request cancelled.":"The request timed out. Press Start to retry.";
  else if(code==CURLE_OPERATION_TIMEDOUT)r.error="The HTTPS request timed out. Check the connection and try again.";
  else if(code!=CURLE_OK&&!(probe&&buffer.truncated&&code==CURLE_WRITE_ERROR))r.error=std::string("HTTPS: ")+(curlError[0]?std::string(curlError).substr(0,220):curl_easy_strerror(code));
  r.body.swap(buffer.bytes);
  size_t end=url.find_first_of("/?#",8);std::string host=url.substr(8,end==std::string::npos?end:end-8);
  char diagnostic[256];_snprintf(diagnostic,sizeof(diagnostic),"HTTPS %s HTTP %ld curl %d %lu ms %u bytes",host.c_str(),status,(int)code,GetTickCount()-started,(unsigned)r.body.size());Trace(diagnostic);
  curl_slist_free_all(list);curl_easy_cleanup(easy);return r;
 }
} http;
class Disk:public YT360::Store {
 std::string Path(const std::string& n){if(n!="account"&&n!="preferences"&&n!="history"&&n!="google"&&n!="player")return "";return "D:\\youtube360-"+n+".json";}
public:
 std::string Read(const std::string& name){std::string p=Path(name);if(p.empty())return "";FILE* f=fopen(p.c_str(),"rb");if(!f)return "";fseek(f,0,SEEK_END);long size=ftell(f);if(size<0||size>(name=="player"?8388608:1048576)){fclose(f);return "";}rewind(f);std::string s((size_t)size,'\0');size_t got=size?fread(&s[0],1,(size_t)size,f):0;fclose(f);return got==(size_t)size?s:"";}
 bool Write(const std::string& name,const std::string& bytes){std::string path=Path(name);if(path.empty())return false;std::string tmp=path+".tmp";FILE* f=fopen(tmp.c_str(),"wb");if(!f)return false;bool ok=fwrite(bytes.data(),1,bytes.size(),f)==bytes.size();if(fclose(f))ok=false;if(ok&&MoveFileExA(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;DeleteFileA(tmp.c_str());return false;}
} disk;
YT360::Client* client=NULL;unsigned ScriptTicks(){return GetTickCount();}YT360::DukScript playerScript("D:\\system\\youtube360\\",ScriptTicks);
void Init(){if(initialized)return;InitializeCriticalSection(&clientLock);InitializeCriticalSection(&segmentLock);InitializeCriticalSection(&sabrLock);client=new YT360::Client(http,disk,0,&playerScript);initialized=true;}
std::string Text(const TiXmlElement* p,const char* k){const TiXmlElement* e=p?p->FirstChildElement(k):NULL;return e&&e->GetText()?e->GetText():"";}
void Property(const char* key,const std::string& value){CGUIWindowHome* w=(CGUIWindowHome*)g_windowManager.GetWindow(WINDOW_HOME);if(w)w->SetProperty(key,value.c_str());}
bool pending=false,authStarting=false,authRestart=false;DWORD pollAt=0,authExpires=0;unsigned authGeneration=0;std::string qrPath;
void ClearQR(){Property("jf.authqr","");Property("jf.authpending","0");Property("jf.authremaining","");if(!qrPath.empty()){DeleteFileA(qrPath.c_str());qrPath.clear();}}
void MakeQR(const std::string& url){
 ClearQR();std::string bmp;if(!YT360::LoginQR(url,bmp))return;
 char name[100];_snprintf(name,sizeof(name),"D:\\youtube360-login-%lu.bmp",GetTickCount());
 FILE* f=fopen(name,"wb");if(!f)return;bool ok=fwrite(bmp.data(),1,bmp.size(),f)==bmp.size();if(fclose(f))ok=false;
 if(ok){qrPath=name;Property("jf.authqr",qrPath);}else DeleteFileA(name);
}
struct AuthJob {std::string body,error;volatile long cancel;bool ok,start;unsigned generation;AuthJob():cancel(0),ok(false),start(false),generation(0){}};
AuthJob* auth=NULL;HANDLE authThread=NULL;
DWORD WINAPI AuthPoll(LPVOID p){AuthJob* a=(AuthJob*)p;if(a->start){std::string config;if(!YT360Native::Dispatch("youtube360://client/v1/auth/reload",config,a->error,&a->cancel))return 0;}a->ok=YT360Native::Dispatch(a->start?"youtube360://client/v1/auth/start?manage=1":"youtube360://client/v1/auth/poll",a->body,a->error,&a->cancel);return 0;}
}
namespace YT360Native {
void Initialize(){Init();}
bool Address(const std::string& s){const std::string prefix="youtube360://client/";return s.compare(0,prefix.size(),prefix)==0;}
bool Dispatch(const std::string& address,std::string& xml,std::string& error,volatile long* cancel,int timeoutSeconds){
 if(!Address(address)){error="Invalid internal client request.";return false;}
 Init();DWORD deadline=GetTickCount()+(std::max)(1,(std::min)(90,timeoutSeconds))*1000;
 while(!TryEnterCriticalSection(&clientLock)){
  if(cancel&&*cancel){error="Request cancelled.";return false;}
  if((LONG)(GetTickCount()-deadline)>=0){error="The request timed out. Please retry.";return false;}
  Sleep(5);
 }
 if(cancel&&*cancel){LeaveCriticalSection(&clientLock);error="Request cancelled.";return false;}
 http.cancel=cancel;http.deadline=deadline;bool ok=false;
 try{
  std::string route=address.substr(std::strlen("youtube360://client"));
  bool prepare=route.find("/v1/prepare.xml")==0;
  if(prepare){EnterCriticalSection(&segmentLock);playbackStatus="Preparing requested quality";LeaveCriticalSection(&segmentLock);}
  ok=client->Handle(route,xml,error);
  if(cancel&&*cancel){ok=false;xml.clear();error="Request cancelled.";}
  if(!ok&&prepare)delete client->TakeSabrSession();
  if(ok&&prepare){TiXmlDocument prepared;prepared.Parse(xml.c_str());RegisterSabr(Text(prepared.RootElement(),"url"),client->TakeSabrSession());}
  if(prepare){EnterCriticalSection(&segmentLock);playbackStatus=client->PlaybackStatus();LeaveCriticalSection(&segmentLock);}
  if(ok&&prepare){EnterCriticalSection(&segmentLock);skipState.Reset();sponsorMonitor.Reset();sponsorToastUntil=0;segments=client->Segments();sponsorStatus=client->SponsorStatus();currentVideo=YT360::Parameter(route,"id");mediaAgent=client->MediaAgent();LeaveCriticalSection(&segmentLock);}
 }catch(const std::exception&){error="The standalone request could not be processed.";}catch(...){error="Unexpected native request failure.";}
 http.cancel=NULL;LeaveCriticalSection(&clientLock);return ok;
}
std::string CurrentVideo(){Init();EnterCriticalSection(&segmentLock);std::string s=currentVideo;LeaveCriticalSection(&segmentLock);return s;}
double SponsorTarget(double position){if(!initialized)return -1;EnterCriticalSection(&segmentLock);unsigned now=GetTickCount();if(sponsorMonitor.Observe(position,now))sponsorToastUntil=now+3000;double at=skipState.Update(segments,position);if(at>=0)sponsorMonitor.Request(position,at,now);LeaveCriticalSection(&segmentLock);return at;}
std::string SponsorLabel(){if(!initialized)return "SponsorBlock: no video loaded";EnterCriticalSection(&segmentLock);std::string s=(LONG)(sponsorToastUntil-GetTickCount())>0?"Sponsor skipped":"SponsorBlock: "+sponsorStatus;LeaveCriticalSection(&segmentLock);return s;}
std::string DebugState(){if(!initialized)return "Client not initialized";EnterCriticalSection(&segmentLock);char stats[200];_snprintf(stats,sizeof(stats),"Segments: %u   Skips: %u requested, %u observed, %u timed out",(unsigned)segments.size(),sponsorMonitor.requested,sponsorMonitor.observed,sponsorMonitor.timedOut);std::string s="SponsorBlock: "+sponsorStatus+"\n"+stats+"\nVideo: "+currentVideo+"\n"+playbackStatus;LeaveCriticalSection(&segmentLock);return s;}
void ResetSponsor(){if(!initialized)return;EnterCriticalSection(&segmentLock);skipState.Reset();LeaveCriticalSection(&segmentLock);}
std::string MediaAgent(const std::string& url){if(!initialized||!YT360::MediaURL(url))return "";EnterCriticalSection(&segmentLock);std::string agent=mediaAgent;LeaveCriticalSection(&segmentLock);return agent;}
void ConfigureGoogle(){
 JF360::CaptureLog(2,"Google configuration import selected");
 VECSOURCES drives;g_mediaManager.GetLocalDrives(drives);CStdString selected="D:\\youtube360-google.json";
 if(!CGUIDialogFileBrowser::ShowAndGetFile(drives,".json","Choose Google TV OAuth JSON",selected))return;
 XFILE::CFile file;if(!file.Open(selected.c_str(),READ_NO_CACHE)){JF360::NoticeUI("Could not read the Google setup file.");return;}
 __int64 size=file.GetLength();if(size<=0||size>65536){file.Close();JF360::NoticeUI("Choose the small JSON file downloaded from Google Cloud.");return;}
 std::string bytes((size_t)size,'\0');size_t at=0;while(at<bytes.size()){unsigned got=file.Read(&bytes[at],bytes.size()-at);if(!got)break;at+=got;}file.Close();
 if(at!=bytes.size()){JF360::NoticeUI("The Google setup file could not be read completely.");return;}
 CancelSignIn();Init();std::string error;EnterCriticalSection(&clientLock);bool ok=client->ImportGoogleConfig(bytes,error);LeaveCriticalSection(&clientLock);bytes.assign(bytes.size(),'\0');
 if(!ok){JF360::NoticeUI(error);return;}RefreshAccount();Property("jf.accountnotice","Google setup imported. Preparing your sign-in code.");SignIn();
}
void SignIn(){
 if(pending)return;if(authThread){authRestart=true;return;}
 JF360::CaptureLog(2,"Google QR sign-in requested");ClearQR();authExpires=0;authStarting=true;pending=true;authRestart=false;++authGeneration;
 Property("jf.authcode","");Property("jf.authurl","");Property("jf.authremaining","");Property("jf.authstarting","1");Property("jf.authpending","1");Property("jf.signinlabel","Getting a code...");Property("jf.accountnotice","Preparing Google sign-in.");
 auth=new AuthJob();auth->start=true;auth->generation=authGeneration;authThread=CreateThread(NULL,0,AuthPoll,auth,0,NULL);
 if(!authThread){delete auth;auth=NULL;pending=false;authStarting=false;Property("jf.authstarting","0");Property("jf.authpending","0");Property("jf.signinlabel","Try sign-in again");Property("jf.accountnotice","Could not start the sign-in request.");}
}
bool PollLogin(){
 if(authThread&&WaitForSingleObject(authThread,0)==WAIT_OBJECT_0){
  CloseHandle(authThread);authThread=NULL;TiXmlDocument d;d.Parse(auth->body.c_str());std::string status=Text(d.RootElement(),"status"),error=auth->error;bool ok=auth->ok,start=auth->start;unsigned generation=auth->generation;delete auth;auth=NULL;
  if(generation!=authGeneration){if(authRestart){authRestart=false;SignIn();}return false;}
  if(!ok){pending=false;authStarting=false;ClearQR();Property("jf.authstarting","0");Property("jf.authcode","");Property("jf.authurl","");Property("jf.signinlabel","Try sign-in again");Property("jf.accountnotice",error);return false;}
  if(start){
   authStarting=false;Property("jf.authstarting","0");const TiXmlElement* root=d.RootElement();std::string code=Text(root,"code"),url=Text(root,"url");
   MakeQR(Text(root,"qr").empty()?url:Text(root,"qr"));Property("jf.authpending","1");Property("jf.authcode",code);Property("jf.authurl",url);Property("jf.signinlabel","Waiting for approval");
   Property("jf.accountnotice",Text(root,"complete")=="true"?"Scan the QR code with your phone and approve Google sign-in.":"Scan the QR code or open the address on your phone. Enter the confirmation code and approve.");
   int interval=atoi(Text(root,"interval").c_str());if(interval<1||interval>300)interval=5;pollAt=GetTickCount()+interval*1000;
   int expires=atoi(Text(root,"expires").c_str());authExpires=GetTickCount()+(std::max)(1,(std::min)(86400,expires))*1000;
   if(qrPath.empty())Property("jf.accountnotice","Open the displayed Google address on your phone and enter the code. The QR image could not be saved.");
  }else if(status=="authorized"){
   pending=false;ClearQR();RefreshAccount();Property("jf.signinlabel","Google account connected");Property("jf.accountnotice","Signed in. Your account connection is saved on this Xbox.");return true;
  }else{
   int interval=atoi(Text(d.RootElement(),"interval").c_str());if(interval<1||interval>300)interval=5;
   std::string warning=Text(d.RootElement(),"warning");if(!warning.empty())Property("jf.accountnotice",warning);pollAt=GetTickCount()+interval*1000;
  }
 }
 if(pending&&!authStarting){int left=(std::max)(0,(int)((LONG)(authExpires-GetTickCount())/1000));char countdown[90];_snprintf(countdown,sizeof(countdown),"Waiting for approval. Code expires in %d:%02d",left/60,left%60);Property("jf.authremaining",countdown);}
 if(pending&&!authStarting&&!authThread&&(LONG)(GetTickCount()-pollAt)>=0){auth=new AuthJob();auth->generation=authGeneration;authThread=CreateThread(NULL,0,AuthPoll,auth,0,NULL);if(!authThread){delete auth;auth=NULL;pending=false;ClearQR();Property("jf.accountnotice","Could not continue the sign-in request. Try again.");Property("jf.signinlabel","Try sign-in again");}}
 return false;
}
void CancelSignIn(){pending=false;authStarting=false;authRestart=false;Property("jf.authstarting","0");Property("jf.signinlabel","Sign in");Property("jf.accountnotice","Sign-in cancelled.");++authGeneration;if(auth)auth->cancel=1;ClearQR();std::string xml,error;Dispatch("youtube360://client/v1/auth/cancel",xml,error);RefreshAccount();}
void SignOut(){CancelSignIn();TiXmlDocument doc;std::string e;if(!JF360::Request("/v1/auth/signout",doc,e))JF360::NoticeUI(e);else{Property("jf.signinlabel","Sign in");Property("jf.bridge","Browse as a guest, or connect your Google account.");JF360::NoticeUI("Signed out on this Xbox.");}}
void RefreshAccount(){
 std::string xml,error;TiXmlDocument doc;
 if(!Dispatch("youtube360://client/v1/auth/status",xml,error)){Property("jf.accountnotice",error);return;}
 doc.Parse(xml.c_str());bool configured=Text(doc.RootElement(),"configured")=="true",connected=Text(doc.RootElement(),"status")=="authorized";
 Property("jf.googleconfigured",configured?"true":"false");Property("jf.googleconnected",connected?"true":"false");
 if(!pending){Property("jf.authcode","");Property("jf.authurl","");Property("jf.signinlabel",connected?"Reconnect account":configured?"Get confirmation code":"Set up Google sign-in");Property("jf.accountnotice",connected?"Your Google account is connected.":configured?"Ready to connect your Google account.":"One-time setup: import the TV OAuth JSON downloaded from Google Cloud. Then sign in by scanning the QR code.");}
}
void TestConnection(){TiXmlDocument doc;std::string e;if(!JF360::Request("/v1/diagnostics",doc,e)){JF360::NoticeUI(e);return;}const TiXmlElement* r=doc.RootElement();JF360::NoticeUI("YouTube: "+Text(r,"youtube"),"Google: "+Text(r,"google")+"   SponsorBlock: "+Text(r,"sponsor")+". Details are in the debug log.");}
void SponsorSettings(){
 TiXmlDocument doc;std::string error;if(!JF360::Request("/v1/preferences",doc,error)){JF360::NoticeUI(error);return;}
 CGUIDialogSelect* s=(CGUIDialogSelect*)g_windowManager.GetWindow(WINDOW_DIALOG_SELECT);if(!s)return;
 bool on=Text(doc.RootElement(),"sponsor")=="true";s->Reset();s->SetHeading(std::string("SponsorBlock"));s->Add(on?"Sponsor segments: On":"Sponsor segments: Off");s->Add("Skip sponsors, intros, and outros");s->Add("Disable all segment skipping");s->DoModal();int n=s->GetSelectedLabel();if(n<0)return;
 std::string route=n==0?std::string("/v1/preferences?sponsor=")+(on?"0":"1"):n==1?"/v1/preferences?sponsor=1&intro=1&outro=1":"/v1/preferences?sponsor=0&intro=0&outro=0";
 if(!JF360::Request(route,doc,error))JF360::NoticeUI(error);else{EnterCriticalSection(&segmentLock);segments.clear();sponsorMonitor.Reset();bool enabled=Text(doc.RootElement(),"sponsor")=="true"||Text(doc.RootElement(),"intro")=="true"||Text(doc.RootElement(),"outro")=="true";sponsorStatus=enabled?"On, reopen the video to load segments":"Off";LeaveCriticalSection(&segmentLock);JF360::NoticeUI("SponsorBlock settings saved.","They apply when the next video opens.");}
}
}

#include "SabrNative.inc"
