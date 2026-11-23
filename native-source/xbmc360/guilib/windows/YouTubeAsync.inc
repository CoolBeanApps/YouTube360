// Metadata workers never enter the app-wide loading/captured-backdrop path.
// Start, Cancel and Poll are called only on the UI thread; Fetch owns network IO.
class YouTubeAsync {
 FetchJob* m_job;HANDLE m_thread;std::string m_next;bool m_accept;
 void Launch(){
  if(m_next.empty())return;m_job=new FetchJob();m_job->url="youtube360://client"+m_next;m_job->timeout=30;m_next.clear();m_accept=true;
  m_thread=CreateThread(NULL,0,Fetch,m_job,0,NULL);if(!m_thread){m_job->failure="Could not start this request.";m_job->done=1;}
 }
public:
 YouTubeAsync():m_job(NULL),m_thread(NULL),m_accept(false){}
 ~YouTubeAsync(){if(m_job){InterlockedExchange(&m_job->cancel,1);if(m_thread){WaitForSingleObject(m_thread,INFINITE);CloseHandle(m_thread);}delete m_job;}}
 void Start(const std::string& route){m_next=route;if(m_job){m_accept=false;InterlockedExchange(&m_job->cancel,1);}else Launch();}
 void Cancel(){m_next.clear();m_accept=false;if(m_job)InterlockedExchange(&m_job->cancel,1);}
 bool Pending() const{return m_job!=NULL||!m_next.empty();}
 bool Poll(TiXmlDocument& doc,std::string& error){
  if(!m_job||!m_job->done||(m_thread&&WaitForSingleObject(m_thread,0)!=WAIT_OBJECT_0))return false;
  bool accept=m_accept,ok=m_job->ok;std::string result=m_job->response;error=m_job->failure;
  if(m_thread){CloseHandle(m_thread);m_thread=NULL;}delete m_job;m_job=NULL;
  if(!m_next.empty()){Launch();return false;}if(!accept)return false;
  if(!ok){if(error.empty())error="This request failed. Please retry.";return true;}
  if(result.find("<!DOCTYPE")!=std::string::npos||result.find("<!ENTITY")!=std::string::npos){error="Unsupported metadata response.";return true;}
  doc.Clear();doc.Parse(result.c_str());if(doc.Error())error="Invalid metadata response.";else error.clear();return true;
 }
};
