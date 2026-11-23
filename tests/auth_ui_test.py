"""Run unchanged production QR-start/poll/cancel functions with host UI/Win APIs."""
from pathlib import Path
import re,subprocess
root=Path(__file__).resolve().parents[1];native=(root/'src/YouTubeNative.cpp').read_text()
job=re.search(r'struct AuthJob \{.*?\nDWORD WINAPI AuthPoll\(.*?\n',native,re.S).group(0)
functions=native[native.index('void SignIn(){'):native.index('void SignOut(){')]
prefix=r'''
#include <thread>
#include <atomic>
#include <chrono>
#include <map>
#include <string>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <iostream>
#include "tinyxml.h"
#define WINAPI
#define _snprintf snprintf
typedef long LONG;typedef unsigned long DWORD;typedef void* LPVOID;
const DWORD WAIT_OBJECT_0=0,WAIT_TIMEOUT=258;
std::atomic<DWORD> ticks(100);std::atomic<bool> hold(false),started(false),approved(false),deny(false);bool failThread=false;
DWORD GetTickCount(){return ticks;}struct Thread{std::thread task;std::atomic<bool> done;Thread():done(false){}};typedef Thread* HANDLE;
HANDLE CreateThread(void*,size_t,DWORD(*fn)(LPVOID),LPVOID arg,DWORD,DWORD*){if(failThread)return NULL;Thread* t=new Thread;t->task=std::thread([=]{fn(arg);t->done=true;});return t;}
DWORD WaitForSingleObject(HANDLE h,DWORD){return h->done?WAIT_OBJECT_0:WAIT_TIMEOUT;}void CloseHandle(HANDLE h){h->task.join();delete h;}
std::map<std::string,std::string> properties;bool pending=false,authStarting=false,authRestart=false;DWORD pollAt=0,authExpires=0;unsigned authGeneration=0;std::string qrPath;
void Property(const char* k,const std::string& v){properties[k]=v;}
std::string Text(const TiXmlElement* p,const char* k){const TiXmlElement* e=p?p->FirstChildElement(k):NULL;return e&&e->GetText()?e->GetText():"";}
void ClearQR(){qrPath.clear();Property("jf.authpending","0");Property("jf.authqr","");}
void MakeQR(const std::string& s){qrPath="host-image";Property("jf.authqr",s);}
namespace JF360 {void CaptureLog(int,const char*){}}
namespace YT360Native {
bool Dispatch(const std::string& url,std::string& body,std::string& error,volatile long* cancel=0,int=25){
 if(url.find("/start?")!=std::string::npos){started=true;while(hold&&!(*cancel))std::this_thread::yield();if(deny){error="start failed";return false;}body="<auth><status>pending</status><code>ABCD-EFGH</code><url>https://www.google.com/device</url><qr>https://www.google.com/device</qr><private>private-device-code</private><interval>5</interval><expires>60</expires></auth>";return true;}
 if(url.find("/poll")!=std::string::npos){body=approved?"<auth><status>authorized</status></auth>":"<auth><status>pending</status><interval>5</interval></auth>";return true;}
 body="<auth><configured>true</configured></auth>";return true;
}
void RefreshAccount(){Property("jf.googleconnected",approved?"true":"false");if(!pending){Property("jf.authcode","");Property("jf.authurl","");}}
void SignIn();bool PollLogin();void CancelSignIn();
}
'''
main=r'''
int checks=0;void Check(bool ok,const char* label){checks++;if(!ok){std::cerr<<"FAILED: "<<label<<"\n";std::exit(1);}}
bool Reap(bool* authorized=NULL){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(2);while(std::chrono::steady_clock::now()<until){if(YT360Native::PollLogin()){if(authorized)*authorized=true;}if(!authThread)return true;std::this_thread::yield();}return false;}
int main(){using namespace YT360Native;
 hold=true;started=false;auto before=std::chrono::steady_clock::now();SignIn();Check(pending&&authStarting&&std::chrono::steady_clock::now()-before<std::chrono::milliseconds(200),"request QR without waiting for network");
 Check(!PollLogin()&&properties["jf.authcode"].empty(),"render/poll can continue before Google responds");hold=false;Check(Reap()&&pending&&!authStarting,"finish QR-start worker and begin polling stage");
 Check(properties["jf.authcode"]=="ABCD-EFGH"&&properties["jf.authqr"]=="https://www.google.com/device","publish Google's verification URL and user code to QR view");
 bool leak=false;for(auto& p:properties)if(p.second.find("private-device-code")!=std::string::npos)leak=true;Check(!leak,"private device code never appears in UI properties");
 ticks+=5000;Check(Reap()&&pending,"authorization-pending keeps the QR flow active");approved=true;ticks+=5000;bool authorized=false;Check(Reap(&authorized)&&authorized&&!pending&&properties["jf.googleconnected"]=="true","phone approval completes the account connection");
 approved=false;hold=true;SignIn();CancelSignIn();hold=false;Check(Reap()&&!pending&&qrPath.empty()&&properties["jf.authcode"].empty(),"cancel discards stale QR response and removes the displayed code");
 deny=true;SignIn();Check(Reap()&&!pending&&!authStarting&&properties["jf.accountnotice"]=="start failed","failed code request returns to a readable retry state");deny=false;
 failThread=true;SignIn();Check(!pending&&!authThread&&auth==NULL&&properties["jf.authstarting"]=="0","thread creation failure leaves no pending sign-in or worker allocation");
 std::cout<<checks<<" production QR UI lifecycle checks passed (host API adapters)\n";
}
'''
out=root/'build/auth-ui-host';out.mkdir(parents=True,exist_ok=True);(out/'test.cpp').write_text(prefix+job+'\nnamespace YT360Native {\n'+functions+'\n}\n'+main)
xml=root/'native-source/xbmc360/guilib/tinyxml';src=(xml/'tinyxml.cpp').read_text().replace('#define USE_XBMC_FILESYSTEM','// Host standard IO adapter.').replace('bool TiXmlBase::condenseWhiteSpace = true;','bool TiXmlBase::condenseWhiteSpace = false;');(out/'tinyxml.cpp').write_text(src)
command=['g++','-std=c++11','-O2','-pthread','-I'+str(xml),str(out/'test.cpp'),str(out/'tinyxml.cpp')]+[str(xml/n) for n in ['tinyxmlparser.cpp','tinyxmlerror.cpp','tinystr.cpp']]+['-o',str(out/'test')]
subprocess.run(command,check=True);subprocess.run([str(out/'test')],check=True,timeout=15)
