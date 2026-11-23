// Exercise the production metadata task with host thread/API adapters.
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <string>
#include <iostream>
#include <cstdlib>
#include "tinyxml.h"
typedef long LONG;typedef unsigned long DWORD;typedef void* LPVOID;
const DWORD INFINITE=0xffffffff,WAIT_OBJECT_0=0,WAIT_TIMEOUT=258;
struct Thread {std::thread task;std::atomic<bool> done;Thread():done(false){}};
typedef Thread* HANDLE;
LONG InterlockedExchange(std::atomic<LONG>* value,LONG next){return value->exchange(next);}
HANDLE CreateThread(void*,size_t,DWORD(*fn)(LPVOID),LPVOID argument,DWORD,DWORD*){
 Thread* thread=new Thread();thread->task=std::thread([=](){fn(argument);thread->done=true;});return thread;
}
DWORD WaitForSingleObject(HANDLE thread,DWORD timeout){if(timeout==INFINITE){thread->task.join();return WAIT_OBJECT_0;}return thread->done?WAIT_OBJECT_0:WAIT_TIMEOUT;}
void CloseHandle(HANDLE thread){if(thread->task.joinable())thread->task.join();delete thread;}
struct FetchJob {std::string url,response,failure;int timeout;bool ok;std::atomic<LONG> done,cancel;FetchJob():timeout(0),ok(false),done(0),cancel(0){}};
std::mutex fixtureMutex;std::condition_variable fixtureReady;bool releaseSlow=false;std::atomic<int> calls(0);
DWORD Fetch(LPVOID context){
 FetchJob* job=(FetchJob*)context;calls++;
 if(job->url.find("slow")!=std::string::npos){std::unique_lock<std::mutex> lock(fixtureMutex);fixtureReady.wait(lock,[]{return releaseSlow;});}
 if(job->url.find("network-error")!=std::string::npos)job->failure="network failed";
 else{job->ok=true;job->response=job->url.find("invalid")!=std::string::npos?"<broken>":job->url.find("latest")!=std::string::npos?"<latest/>":"<old/>";}
 job->done=1;return 0;
}
#include "../native-source/xbmc360/guilib/windows/YouTubeAsync.inc"
int checks=0;void Check(bool ok,const char* label){checks++;if(!ok){std::cerr<<"FAILED: "<<label<<"\n";std::exit(1);}}
bool Complete(YouTubeAsync& task,TiXmlDocument& doc,std::string& error){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(std::chrono::steady_clock::now()<until){if(task.Poll(doc,error))return true;std::this_thread::yield();}return false;}
int main(){
 YouTubeAsync task;TiXmlDocument doc;std::string error;
 task.Start("/slow");Check(task.Pending(),"starting metadata does not wait for the network");
 Check(!task.Poll(doc,error),"render loop can continue while a server is blocked");
 task.Start("/discarded");task.Start("/latest");Check(task.Pending(),"replacing a blocked request queues without joining it");
 {std::lock_guard<std::mutex> lock(fixtureMutex);releaseSlow=true;}fixtureReady.notify_all();
 Check(Complete(task,doc,error)&&error.empty()&&std::string(doc.RootElement()->Value())=="latest","discard canceled/stale responses and apply only the newest request");
 Check(calls==2,"do not dispatch a superseded queued request");
 task.Start("/old");Check(Complete(task,doc,error)&&std::string(doc.RootElement()->Value())=="old","reuse a document without retaining its earlier root");
 task.Start("/network-error");Check(Complete(task,doc,error)&&error=="network failed","preserve network errors without a loading dialog");
 task.Start("/invalid");Check(Complete(task,doc,error)&&!error.empty(),"reject malformed response XML");
 {std::lock_guard<std::mutex> lock(fixtureMutex);releaseSlow=false;}
 task.Start("/slow");task.Cancel();Check(task.Pending()&&!task.Poll(doc,error),"closing a drawer cancels without waiting for its worker");
 {std::lock_guard<std::mutex> lock(fixtureMutex);releaseSlow=true;}fixtureReady.notify_all();
 auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);bool applied=false;while(task.Pending()&&std::chrono::steady_clock::now()<until){if(task.Poll(doc,error))applied=true;std::this_thread::yield();}
 Check(!applied&&!task.Pending(),"a closed drawer reaps its worker without receiving a canceled result");
 std::cout<<checks<<" asynchronous lifecycle checks passed (host thread adapters)\n";
}
