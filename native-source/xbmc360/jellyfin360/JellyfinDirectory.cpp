// Standalone YouTube directory and local watch-position reporting.
#include <xtl.h>
#include "JellyfinDirectory.h"
#include "JellyfinUI.h"
#include "Protocol.h"
#include "youtube360/YouTubeNative.h"
#include "youtube360/YouTubeClient.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/dialogs/GUIDialogKeyboard.h"
#include "FileItem.h"
#include "video/VideoInfoTag.h"
#include <deque>
namespace {
CRITICAL_SECTION queueLock;bool started=false;std::deque<std::string> queue;
DWORD WINAPI Reports(LPVOID){for(;;){std::string request;EnterCriticalSection(&queueLock);if(!queue.empty()){request=queue.front();queue.pop_front();}LeaveCriticalSection(&queueLock);if(request.empty()){Sleep(80);continue;}std::string response,error;YT360Native::Dispatch(request,response,error);}return 0;}
void Enqueue(const std::string& request){if(!started){InitializeCriticalSection(&queueLock);started=true;HANDLE h=CreateThread(NULL,0,Reports,NULL,0,NULL);if(h)CloseHandle(h);}EnterCriticalSection(&queueLock);if(queue.size()>=12)queue.pop_front();queue.push_back(request);LeaveCriticalSection(&queueLock);}
}
namespace JF360 {
bool Connection(Config& config){YT360Native::Initialize();config.bridge="youtube360://client";config.key="local-native-client";config.server="YouTube";config.username="";return true;}
void Setup(){YT360Native::SignIn();}
void Search(){CStdString query;if(CGUIDialogKeyboard::ShowAndGetInput(query,"Search YouTube",false))g_windowManager.ActivateWindow(WINDOW_HOME,("jellyfin://search/"+Encode(query.c_str())+"/").c_str());}
void PollPlayback(const char* path,double seconds,bool playing,bool paused){static std::string previous;static double lastSeconds=0;static DWORD due=0;std::string current=playing&&path&&YT360::MediaURL(path)?YT360Native::CurrentVideo():"";Config c;Connection(c);if(current!=previous){if(!previous.empty())Enqueue(EventUrl(c,previous,"stop",lastSeconds,false));previous=current;due=0;}if(!current.empty()){lastSeconds=seconds;if(!due||GetTickCount()-due>15000){Enqueue(EventUrl(c,current,"progress",seconds,paused));due=GetTickCount();}}}
}
bool XFILE::CJellyfinDirectory::GetDirectory(const CStdString& path,CFileItemList& list){JF360::Config config;JF360::Connection(config);std::string response,error;if(!YT360Native::Dispatch(JF360::ListingUrl(config,path.c_str()),response,error)){JF360::NoticeUI(error);return false;}std::vector<JF360::Item> rows;if(!JF360::ParseDirectory(response,config,rows,error)){JF360::NoticeUI(error);return false;}for(size_t i=0;i<rows.size();i++){const JF360::Item& v=rows[i];CFileItemPtr p(new CFileItem(v.label.c_str()));p->SetPath(v.path.c_str());p->m_bIsFolder=true;p->SetThumbnailImage(v.thumb.c_str());p->GetVideoInfoTag()->m_strTitle=v.title.c_str();p->GetVideoInfoTag()->m_strPlot=v.plot.c_str();list.Add(p);}return true;}

