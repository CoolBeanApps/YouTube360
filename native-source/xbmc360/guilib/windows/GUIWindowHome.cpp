#include <xtl.h>
#include <winsockx.h>
#define CURL CURL_HANDLE
#include <curl/curl.h>
#undef CURL
#include "GUIWindowHome.h"
#include "youtube360/YouTubeNative.h"
#include "youtube360/YouTubeClient.h"
#include "youtube360/Sabr.h"
#include "youtube360/TVKeyboard.h"
#include "youtube360/TVSearch.h"
#include "youtube360/TVPlayerLayout.h"
#include "youtube360/updates/UpdateNative.h"
#include "jellyfin360/JellyfinUI.h"
#include "jellyfin360/PlaybackTimeline.h"
#include "jellyfin360/TVState.h"
#include "jellyfin360/PlaybackFeedback.h"
#include "jellyfin360/BrandingMedia.h"
#include "guilib/GUITextBox.h"
#include "guilib/GUIInfoManager.h"
#include "guilib/GUISound.h"
#include "guilib/dialogs/GUIDialogFileBrowser.h"
#include "MediaManager.h"
#include "music/tags/MusicInfoTag.h"
#include "jellyfin360/JellyfinDirectory.h"
#include "filesystem/CurlSessionPool.h"
#include "filesystem/File.h"
#include "URL.h"
#include "Application.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/GUIBaseContainer.h"
#include "guilib/GUIProgressControl.h"
#include "guilib/GUITextureD3D.h"
#include "utils/TimeUtils.h"
#include "guilib/GUIDialog.h"
#include "guilib/dialogs/GUIDialogSelect.h"
#include "guilib/dialogs/GUIDialogKeyboard.h"
#include "guilib/dialogs/GUIDialogOK.h"
#include "guilib/tinyxml/tinyxml.h"
#include "FileItem.h"
#include "video/VideoInfoTag.h"
#include "utils/XEXUtils.h"
#include "utils/SingleLock.h"
#include "utils/CriticalSection.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
extern "C" int xbmc_curl_sockopt_cb(void*,curl_socket_t,curlsocktype);
const int WAIT_WINDOW=13701,CONTROLS_WINDOW=13700,OPTIONS_WINDOW=13702,ART_WINDOW=13703,STYLE_WINDOW=13704,MUSIC_WINDOW=13705,INTRO_WINDOW=13706,DEBUG_WINDOW=13707;
bool busy=false,videoTransition=false,focusTimeline=false;
bool startupPending=false;DWORD startupAt=0;int keyboardFocus=1600;
CCriticalSection logLock;
std::vector<std::string> debugLines;DWORD ratingUntil=0;bool musicOpen=false,introRunning=false;volatile LONG pendingNext=0;
JF360::SeekFeedback seekFeedback;
std::string lastPlayerError; DWORD lastErrorTime=0; volatile LONG pendingFailure=0;
bool playbackBuffering=false;
DWORD playbackBufferingAt=0;
std::string T(const TiXmlElement* e,const char* name) {const TiXmlElement* v=e?e->FirstChildElement(name):NULL;return v&&v->GetText()?v->GetText():"";}
CGUIWindowHome* HomeWindow(){return (CGUIWindowHome*)g_windowManager.GetWindow(WINDOW_HOME);}
void Prop(const char* key,const std::string& value){CGUIWindowHome* w=HomeWindow();if(w)w->SetProperty(key,value.c_str());}
struct Preferences {
 std::string quality,accent,selector,captionSize,captionStyle,musicView,savedBridge,savedName,savedArtwork;
 int pauseMinutes;bool loadingStatus,debugOverlay,introEnabled;
 Preferences():quality("original"),accent("ffff0033"),selector("ffffffff"),captionSize("medium"),captionStyle("shadow"),musicView("cover"),pauseMinutes(5),loadingStatus(false),debugOverlay(false),introEnabled(false){}
 void Load(){TiXmlDocument d;if(d.LoadFile("D:\\youtube360-settings.xml")){const TiXmlElement* r=d.RootElement();quality=T(r,"quality");accent=T(r,"accent");selector=JF360::SelectorColor(T(r,"selector"));
  if(!T(r,"captionSize").empty())captionSize=T(r,"captionSize");if(!T(r,"captionStyle").empty())captionStyle=T(r,"captionStyle");if(!T(r,"pauseMinutes").empty())pauseMinutes=atoi(T(r,"pauseMinutes").c_str());
  if(!T(r,"musicView").empty())musicView=T(r,"musicView");
  loadingStatus=T(r,"loadingStatus")=="true";debugOverlay=T(r,"debugOverlay")=="true";introEnabled=T(r,"introEnabled")!="false";savedBridge=T(r,"savedBridge");savedName=T(r,"savedName");savedArtwork=T(r,"savedArtwork");
 }
  if(quality!="360p"&&quality!="480p"&&quality!="720p"&&quality!="1080p"&&quality!="original"&&quality!="direct-mp4")
   quality="original";
  if(accent.size()!=8||accent.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)accent="ffff0033";
  if(accent=="ffeb526b")accent="ffe50914";
  if(captionSize!="small"&&captionSize!="medium"&&captionSize!="large")captionSize="medium";
  if(captionStyle!="shadow"&&captionStyle!="box"&&captionStyle!="yellow")captionStyle="shadow";
  if(musicView!="split"&&musicView!="cover"&&musicView!="backdrop")musicView="cover";
  if(pauseMinutes!=0&&pauseMinutes!=5&&pauseMinutes!=10)pauseMinutes=5;Apply();
 }
 void Apply(){Prop("jf.musicView",musicView);Prop("jf.musicViewLabel",musicView=="split"?"Split view":musicView=="backdrop"?"Backdrop view":"Cover view");unsigned rgb=strtoul(accent.c_str()+2,NULL,16);unsigned luma=(((rgb>>16)&255)*2126+((rgb>>8)&255)*7152+(rgb&255)*722)/10000;Prop("jf.accentText",luma>135?"ff101014":"ffffffff");Prop("jf.accent",accent);Prop("jf.selector",selector);const char* selectorName=selector=="ffffffff"?"White":selector=="ffff0033"?"YouTube red":selector=="ffaa5cc3"?"Purple":selector=="ff43d69a"?"Green":selector=="ffffa640"?"Orange":selector=="ffe50914"?"Red":"Custom";Prop("jf.selectorName",selectorName);for(int key=0;key<10;key++){char property[24];_snprintf(property,sizeof(property),"jf.key%d",key);Prop(property,std::string(1,"1234567890"[key]));}for(int i=0;i<YT360::Keyboard::Count;i++){char key[32];_snprintf(key,sizeof(key),"jf.searchkey%d",i);char value=YT360::Keyboard::Key(YT360::Keyboard::First+i);if(value>='a'&&value<='z')value-=32;Prop(key,std::string(1,value));}Prop("jf.quality",quality);Prop("jf.captionSize",captionSize);Prop("jf.captionStyle",captionStyle);Prop("jf.captionColor",captionStyle=="yellow"?"ffffe66d":"ffffffff");Prop("jf.captionShadow","ff000000");Prop("jf.saverSetting",pauseMinutes==0?"Off":pauseMinutes==10?"After 10 minutes paused":"After 5 minutes paused");
  Prop("jf.loadingStatus",loadingStatus?"true":"false");Prop("jf.loadingSetting",loadingStatus?"Loading status text: On":"Loading status text: Off");Prop("jf.debugSetting",debugOverlay?"Debug overlay: On":"Debug overlay: Off");Prop("jf.introSetting",introEnabled?"Custom intro: On":"Custom intro: Off");
  const char* files[]={"background.png","fallback-wide.png","fallback-poster.png"};const char* properties[]={"jf.themebackground","jf.fallbackwide","jf.fallbackposter"};const char* defaults[]={"jf-background.png","jf-wide-fallback.png","jf-poster-fallback.png"};for(int i=0;i<3;i++){std::string path=std::string("D:\\theme\\")+files[i];Prop(properties[i],XFILE::CFile::Exists(path.c_str())?path:defaults[i]);}
 }
 void Save(){TiXmlDocument d;TiXmlElement* r=new TiXmlElement("settings");d.LinkEndChild(r);char minutes[8];_snprintf(minutes,sizeof(minutes),"%d",pauseMinutes);
  const char* names[]={"quality","accent","captionSize","captionStyle","pauseMinutes","loadingStatus","debugOverlay","introEnabled","savedBridge","savedName","savedArtwork","musicView","selector"};
  std::string values[]={quality,accent,captionSize,captionStyle,minutes,loadingStatus?"true":"false",debugOverlay?"true":"false",introEnabled?"true":"false",savedBridge,savedName,savedArtwork,musicView,selector};
  for(int i=0;i<13;i++){TiXmlElement* e=new TiXmlElement(names[i]);e->LinkEndChild(new TiXmlText(values[i].c_str()));r->LinkEndChild(e);}if(!d.SaveFile("D:\\youtube360-settings.xml"))JF360::NoticeUI("Could not save preferences.","Check that the app folder is writable.");Apply();}
} prefs;
struct Detail {
 std::string channelId,channel;std::string id,type,title,plot,poster,backdrop,next,meta,credits,rating,series,episodeHeader,path,artist,album;
 double duration,resume;
 std::vector<int> subIds;std::vector<std::string> subLabels;std::vector<bool> subText;
 std::vector<double> chapters;std::vector<std::string> chapterNames;
 Detail():duration(0),resume(0){}
};
Detail detail,playing,hero,pendingHero;extern std::vector<Detail> musicHistory;extern bool musicGoingBack;
std::vector<Detail> showcase;
JF360::PausedIdle pausedIdle;
std::vector<JF360::CaptionCue> captions;
std::string captionItem,captionFailedItem;int captionTrack=-1,playBurnSubtitle=-1,captionFailedTrack=-1;DWORD captionFailedAt=0;
std::string failedReplayPath;double failedReplayAt=0;volatile LONG failedReplay=0;
std::string searchText,searchKind="videos";YT360::TVSearch searchState;bool searchFocusResults=false;DWORD searchStartedAt=0;

std::string playQuality="480p",playSession;
int playSubtitle=-1;
double playBase=0;
bool active=false,changing=false;
bool playbackRecoveryUsed=false;DWORD playOpenedAt=0;double recoveryPosition=0;
std::string Clock(double seconds){int t=(int)(seconds<0?0:seconds);char b[48];if(t>=3600)_snprintf(b,sizeof(b),"%d:%02d:%02d",t/3600,t/60%60,t%60);else _snprintf(b,sizeof(b),"%d:%02d",t/60,t%60);return b;}
double Position(){return active?playBase+g_application.GetTime():0;}
int Select(const char* heading,const std::vector<std::string>& labels){CGUIDialogSelect* d=(CGUIDialogSelect*)g_windowManager.GetWindow(WINDOW_DIALOG_SELECT);if(!d)return -1;d->Reset();d->SetHeading(std::string(heading));for(size_t i=0;i<labels.size();i++)d->Add(labels[i].c_str());d->DoModal();return d->GetSelectedLabel();}
void UpdateSeekFeedback(){CGUIWindowHome* w=HomeWindow();if(!w)return;bool visible=active&&playing.type!="Audio"&&seekFeedback.Visible(GetTickCount());w->SetProperty("jf.seekback",visible&&seekFeedback.Direction()<0);w->SetProperty("jf.seekforward",visible&&seekFeedback.Direction()>0);}
std::string ChapterAt(double seconds){std::string label;for(size_t i=0;i<playing.chapters.size();i++)if(playing.chapters[i]<=seconds)label=playing.chapterNames[i];return label;}
void UpdatePosition(){
 UpdateSeekFeedback();
 Prop("jf.playtitle",playing.series.empty()?playing.title:playing.series);Prop("jf.playchannel",playing.channel);Prop("jf.sponsorstatus",YT360Native::SponsorLabel());Prop("jf.playepisode",playing.episodeHeader);Prop("jf.playrating",playing.rating);CGUIWindowHome* w=HomeWindow();if(!w)return;
 double at=Position(),begin=0,end=0;bool range=active&&g_application.m_pPlayer&&g_application.m_pPlayer->GetReplayRange(begin,end);
 if(active)recoveryPosition=at;
 bool buffering=active&&g_application.m_pPlayer&&g_application.m_pPlayer->IsBuffering();
 w->SetProperty("jf.videoload",videoTransition);w->SetProperty("jf.hasnext",!playing.next.empty());w->SetProperty("jf.playback",active||changing);
 w->SetProperty("jf.paused",active&&g_application.IsPaused()&&!buffering);w->SetProperty("jf.bufferknown",range);
 w->SetProperty("jf.buffering",buffering&&!busy);Prop("jf.position",Clock(at)+" / "+Clock(playing.duration));Prop("jf.playelapsed",Clock(at));Prop("jf.playduration",playing.duration>0?Clock(playing.duration):"--:--");Prop("jf.chapter",ChapterAt(at));
 // Packet history has absolute media timestamps. It is a reusable seek range, not a one-second decoder queue estimate.
 Prop("jf.bufferstatus",range?std::string("Available locally: ")+Clock(playBase+begin)+" - "+Clock(playBase+end):"");
 w->SetProperty("jf.playpercent",playing.duration>0?(int)(at*100/playing.duration):0);
 w->SetProperty("jf.bufferpercent",range&&playing.duration>0?(int)(min(playing.duration,playBase+end)*100/playing.duration):0);
 Prop("jf.caption",active?JF360::CaptionAt(captions,at):"");Prop("jf.currenttime",Clock(at));Prop("jf.totaltime",Clock(playing.duration));
 w->SetProperty("jf.music",active&&playing.type=="Audio");w->SetProperty("jf.ratingVisible",active&&playing.type!="Audio"&&!playing.rating.empty()&&(LONG)(ratingUntil-GetTickCount())>0);
 Prop("jf.musictitle",playing.title);Prop("jf.musicartist",playing.artist);Prop("jf.musicalbum",playing.album);Prop("jf.musiccover",playing.poster);
}
void CancelSearch();
void ExitApp(){CancelSearch();g_application.getApplicationMessenger().Quit();}
struct FetchJob {std::string url,response;long status;volatile LONG done,percent,cancel;bool ok;long timeout;unsigned revision;CURLcode result;std::string failure;DWORD elapsed;FetchJob():status(0),done(0),percent(0),cancel(0),ok(false),timeout(45),revision(0),result(CURLE_FAILED_INIT),elapsed(0){}};
FetchJob* blockingJob=NULL;FetchJob* searchJob=NULL;HANDLE searchThread=NULL;FetchJob* brandingJob=NULL;HANDLE brandingThread=NULL;int brandingStage=0;
size_t Receive(char* data,size_t a,size_t b,void* context){FetchJob* job=(FetchJob*)context;if(a&&b>2097152/a)return 0;size_t n=a*b;if(job->response.size()+n>2097152)return 0;job->response.append(data,n);return n;}
int Progress(void* context,double total,double now,double,double){FetchJob* job=(FetchJob*)context;if(total>0)InterlockedExchange(&job->percent,(LONG)(now*100/total));return job->cancel?1:0;}
DWORD WINAPI Fetch(LPVOID context){
 FetchJob* j=(FetchJob*)context;DWORD started=GetTickCount();
 if(YT360Native::Address(j->url)){j->ok=YT360Native::Dispatch(j->url,j->response,j->failure,&j->cancel,(int)j->timeout);j->status=j->ok?200:0;j->result=j->ok?CURLE_OK:CURLE_RECV_ERROR;j->elapsed=GetTickCount()-started;InterlockedExchange(&j->done,1);return 0;}
 CURL_HANDLE* easy=g_curlSessionPool.CreateIndependent();
 if(easy){
  char error[CURL_ERROR_SIZE]={0};
  curl_easy_setopt(easy,CURLOPT_URL,j->url.c_str());
  curl_easy_setopt(easy,CURLOPT_PROTOCOLS,(long)CURLPROTO_HTTP);
  curl_easy_setopt(easy,CURLOPT_FOLLOWLOCATION,0L);
  curl_easy_setopt(easy,CURLOPT_CONNECTTIMEOUT,8L);
  curl_easy_setopt(easy,CURLOPT_TIMEOUT,j->timeout);
  curl_easy_setopt(easy,CURLOPT_NOSIGNAL,1L);
  curl_easy_setopt(easy,CURLOPT_ERRORBUFFER,error);
  curl_easy_setopt(easy,CURLOPT_WRITEFUNCTION,Receive);
  curl_easy_setopt(easy,CURLOPT_WRITEDATA,j);
  curl_easy_setopt(easy,CURLOPT_NOPROGRESS,0L);
  curl_easy_setopt(easy,CURLOPT_PROGRESSFUNCTION,Progress);
  curl_easy_setopt(easy,CURLOPT_PROGRESSDATA,j);
  curl_easy_setopt(easy,CURLOPT_SOCKOPTFUNCTION,xbmc_curl_sockopt_cb);
  j->result=curl_easy_perform(easy);
  curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&j->status);
  j->failure=error[0]?error:curl_easy_strerror(j->result);
  j->ok=j->result==CURLE_OK&&j->status==200&&!j->response.empty();
  curl_easy_cleanup(easy);
 }
 j->elapsed=GetTickCount()-started;InterlockedExchange(&j->done,1);return 0;
}
#include "YouTubeAsync.inc"
#include "YouTubeEngagement.inc"
#include "YouTubeSubscriptions.inc"
void CancelSearch(){if(searchThread){InterlockedExchange(&searchJob->cancel,1);WaitForSingleObject(searchThread,INFINITE);CloseHandle(searchThread);searchThread=NULL;delete searchJob;searchJob=NULL;}}
void SetHero(const Detail& value){hero=value;Prop("jf.herotitle",hero.title);Prop("jf.heroplot",hero.plot);Prop("jf.herometa",hero.meta);Prop("jf.heroplay",hero.type=="Series"?"Browse series":hero.type=="CollectionFolder"||hero.id.empty()?"Open library":hero.resume>0?"Resume":"Play");Prop("jf.backdrop",hero.backdrop);}
Detail Feature(const TiXmlElement* r){Detail v;v.id=T(r,"id");v.path=T(r,"path");v.type=T(r,"type");v.title=T(r,"label");if(v.title.empty())v.title=T(r,"title");if(v.type=="Episode"&&!T(r,"series").empty())v.title=T(r,"series");v.plot=T(r,"plot");v.backdrop=T(r,"backdrop");v.poster=T(r,"thumb");v.rating=T(r,"rating");v.credits=T(r,"credits");v.channelId=T(r,"channelId");v.channel=T(r,"channel");v.artist=T(r,"artist");v.album=T(r,"album");v.rating=T(r,"rating");v.series=T(r,"series");v.episodeHeader=v.type=="Episode"?std::string("S")+T(r,"season")+" : E"+T(r,"episode")+"  "+T(r,"episodetitle"):"";v.meta=T(r,"year")+"   "+v.rating+"   "+T(r,"genres");v.resume=atof(T(r,"resume").c_str())/10000000.0;return v;}
class ArtworkDialog:public CGUIDialog {
 DWORD m_due;size_t m_index;int m_slot;
 void Advance(){if(showcase.empty())return;const Detail& slide=showcase[m_index%showcase.size()];std::string prefix=m_slot?"jf.artB":"jf.artA";Prop((prefix+"image").c_str(),slide.backdrop.empty()?slide.poster:slide.backdrop);Prop((prefix+"title").c_str(),slide.title);Prop((prefix+"plot").c_str(),slide.plot);Prop((prefix+"meta").c_str(),slide.meta);Prop((prefix+"credits").c_str(),slide.credits);Prop("jf.artslot",m_slot?"B":"A");m_index++;m_slot=1-m_slot;m_due=GetTickCount()+14000;}
public:ArtworkDialog():CGUIDialog(ART_WINDOW,"JellyfinArtwork.xml"),m_due(0),m_index(0),m_slot(0){}
 virtual bool OnMessage(CGUIMessage& msg){if(msg.GetMessage()==GUI_MSG_WINDOW_INIT){CGUIDialog::OnMessage(msg);m_slot=0;m_due=0;Advance();return true;}return CGUIDialog::OnMessage(msg);}
 virtual bool OnAction(const CAction&){pausedIdle.Input(GetTickCount());Close();return true;}
 virtual void FrameMove(){CGUIDialog::FrameMove();if((LONG)(GetTickCount()-m_due)>=0)Advance();}
};
class CaptionStyleDialog:public CGUIDialog {
public:CaptionStyleDialog():CGUIDialog(STYLE_WINDOW,"JellyfinCaptionStyle.xml"){}
 virtual bool OnMessage(CGUIMessage& msg){if(msg.GetMessage()==GUI_MSG_CLICKED){int id=msg.GetSenderId();if(id>=1&&id<=3){const char* sizes[]={"small","medium","large"};prefs.captionSize=sizes[id-1];prefs.Save();return true;}if(id>=4&&id<=6){const char* styles[]={"shadow","box","yellow"};prefs.captionStyle=styles[id-4];prefs.Save();return true;}if(id==7){Close();return true;}}return CGUIDialog::OnMessage(msg);}
};
void CaptionStyle(){if(!g_windowManager.GetWindow(STYLE_WINDOW))g_windowManager.Add(new CaptionStyleDialog());((CGUIDialog*)g_windowManager.GetWindow(STYLE_WINDOW))->DoModal();}
bool NativeTrack(const Detail& d,int id){if(d.id==captionFailedItem&&id==captionFailedTrack&&GetTickCount()-captionFailedAt<60000)return false;for(size_t n=0;n<d.subIds.size();n++)if(d.subIds[n]==id)return n<d.subText.size()&&d.subText[n];return false;}
bool LoadCaptions(const Detail& d,int index,std::vector<JF360::CaptionCue>& result){
 if(d.id==captionItem&&index==captionTrack){result=captions;return true;}
 TiXmlDocument doc;std::string error;char number[16];_snprintf(number,sizeof(number),"%d",index);
 if(!JF360::Request("/v1/captions.xml?id="+JF360::Encode(d.id)+"&index="+number,doc,error)){captionFailedItem=d.id;captionFailedTrack=index;captionFailedAt=GetTickCount();JF360::NoticeUI(error,"This standalone client cannot use that caption track.");return false;}
 const TiXmlElement* r=doc.RootElement();if(!r||std::string(r->Value())!="captions")return false;
 for(const TiXmlElement* e=r->FirstChildElement("cue");e&&result.size()<10000;e=e->NextSiblingElement("cue")){JF360::CaptionCue cue;cue.start=atof(e->Attribute("start")?e->Attribute("start"):"-1");cue.end=atof(e->Attribute("end")?e->Attribute("end"):"-1");cue.text=e->GetText()?e->GetText():"";if(cue.start>=0&&cue.end>cue.start&&cue.text.size()<=2400)result.push_back(cue);}
 return true;
}
class WaitDialog:public CGUIDialog {
public:WaitDialog():CGUIDialog(WAIT_WINDOW,"JellyfinLoading.xml"){}
 virtual bool OnAction(const CAction& a){if((a.GetID()==ACTION_NAV_BACK||a.GetID()==ACTION_PREVIOUS_MENU)&&blockingJob)InterlockedExchange(&blockingJob->cancel,1);return true;}
 virtual void Render(){CGUIWindowHome* w=HomeWindow();bool ready=videoTransition?false:CGUITextureD3D::RenderLoadingBackdrop();if(w)w->SetProperty("jf.blurready",ready);CGUIDialog::Render();}
};
class OptionsDialog:public CGUIDialog {
 CFileItemList m_items; std::string m_heading;int m_selected,m_initial;
public:OptionsDialog():CGUIDialog(OPTIONS_WINDOW,"JellyfinOptions.xml"),m_selected(-1),m_initial(0){}
 int Choose(const char* heading,const std::vector<std::string>& labels,int initial){m_heading=heading;m_selected=-1;m_initial=initial;m_items.Clear();for(size_t i=0;i<labels.size();i++){CFileItemPtr p(new CFileItem(labels[i].c_str()));m_items.Add(p);}DoModal();return m_selected;}
 virtual bool OnMessage(CGUIMessage& msg){if(msg.GetMessage()==GUI_MSG_WINDOW_INIT){CGUIDialog::OnMessage(msg);CGUIMessage heading(GUI_MSG_LABEL_SET,GetID(),1);heading.SetLabel(m_heading.c_str());OnMessage(heading);CGUIMessage bind(GUI_MSG_LABEL_BIND,GetID(),3,m_initial,0,&m_items);CGUIDialog::OnMessage(bind);SET_CONTROL_FOCUS(3,0);return true;}if(msg.GetMessage()==GUI_MSG_CLICKED&&msg.GetSenderId()==3){if(msg.GetParam1()==ACTION_SELECT_ITEM){CGUIBaseContainer* list=(CGUIBaseContainer*)GetControl(3);int n=list?list->GetSelectedItem():-1;if(n>=0&&n<m_items.Size()){m_selected=n;Close();}}return true;}return CGUIDialog::OnMessage(msg);}
};
int CompactSelect(const char* heading,const std::vector<std::string>& labels,int initial){if(!g_windowManager.GetWindow(OPTIONS_WINDOW))g_windowManager.Add(new OptionsDialog());return ((OptionsDialog*)g_windowManager.GetWindow(OPTIONS_WINDOW))->Choose(heading,labels,initial);}
void AppUpdates(){
 const YT360::UpdateView view=YT360::GetUpdateView();
 const bool working=view.busy||view.ready;
 std::vector<std::string> choices;
 choices.push_back(working?"Cancel current update":
                  view.available?"Install version "+view.version:"Check GitHub for updates");
 choices.push_back("Update status");
 if(!working){
  choices.push_back(std::string("Channel: ")+YT360::Update::ChannelLabel(view.settings.channel));
  choices.push_back(view.settings.autoCheck?"Check on startup: On":"Check on startup: Off");
 }
 const std::string heading=std::string("YouTube 360 updates | ")+YT360_VERSION;
 const int choice=CompactSelect(heading.c_str(),choices,0);
 std::string error;
 if(choice==0){
  if(working)YT360::CancelUpdate();
  else if(view.available){
   std::vector<std::string> confirm;
   confirm.push_back("Download and restart");
   confirm.push_back("Cancel");
   const std::string label="Install YouTube 360 "+view.version+"?";
   if(CompactSelect(label.c_str(),confirm,1)==0)YT360::InstallUpdate(error);
  }else YT360::CheckUpdates(error);
 }else if(choice==1){
  JF360::NoticeUI(view.status.empty()?"Updates have not been checked yet.":view.status);
 }else if(choice==2){
  std::vector<std::string> channels;
  channels.push_back("Official releases");
  channels.push_back("Developer prereleases");
  const int selected=CompactSelect("Update channel",channels,view.settings.channel==YT360::Update::Developer?1:0);
  if(selected>=0)YT360::SetUpdateChannel(selected==0?YT360::Update::Official:YT360::Update::Developer,error);
 }else if(choice==3){
  YT360::SetUpdateOptions(!view.settings.autoCheck,false,error);
 }
 if(!error.empty())JF360::NoticeUI(error);
}
bool ReadDetail(const std::string& id,Detail& out){TiXmlDocument d;std::string error;if(!JF360::Request("/v1/details.xml?id="+JF360::Encode(id),d,error)){JF360::NoticeUI(error,"A debug log is kept beside default.xex.");return false;}const TiXmlElement* r=d.RootElement();if(!r||std::string(r->Value())!="details"){JF360::NoticeUI("YouTube returned unexpected title data.");return false;}Detail v;v.id=T(r,"id");v.type=T(r,"type");v.title=T(r,"title");v.plot=T(r,"plot");v.poster=T(r,"poster");v.backdrop=T(r,"backdrop");v.next=T(r,"next");v.duration=atof(T(r,"duration").c_str());if(v.duration<=0)v.duration=atof(T(r,"runtime").c_str())*60;v.resume=atof(T(r,"resume").c_str())/10000000.0;v.credits=T(r,"credits");v.channelId=T(r,"channelId");v.channel=T(r,"channel");v.artist=T(r,"artist");v.album=T(r,"album");v.rating=T(r,"rating");v.series=T(r,"series");v.episodeHeader=v.type=="Episode"?std::string("S")+T(r,"season")+" : E"+T(r,"episode")+"  "+T(r,"episodetitle"):"";v.meta=T(r,"year")+"   "+T(r,"rating");if(atoi(T(r,"runtime").c_str())>0)v.meta+="   "+T(r,"runtime")+" min";v.meta+="   "+T(r,"genres");if(!T(r,"score").empty())v.meta+="   Rating "+T(r,"score");const TiXmlElement* subs=r->FirstChildElement("subtitles");for(const TiXmlElement* e=subs?subs->FirstChildElement("track"):NULL;e;e=e->NextSiblingElement("track")){v.subIds.push_back(atoi(e->Attribute("index")?e->Attribute("index"):"-1"));v.subLabels.push_back(e->GetText()?e->GetText():"Subtitle");v.subText.push_back(e->Attribute("text")&&std::string(e->Attribute("text"))=="true");}if(v.subIds.empty()){v.subIds.push_back(-1);v.subLabels.push_back("Off");v.subText.push_back(false);}const TiXmlElement* chapters=r->FirstChildElement("chapters");for(const TiXmlElement* e=chapters?chapters->FirstChildElement("chapter"):NULL;e&&v.chapters.size()<64;e=e->NextSiblingElement("chapter")){double at=atof(e->Attribute("start")?e->Attribute("start"):"-1");if(at>=0&&(v.duration<=0||at<v.duration)){v.chapters.push_back(at);v.chapterNames.push_back(e->Attribute("name")?e->Attribute("name"):"Chapter");}}out=v;return !v.id.empty();}
void Play(const Detail& item,double seconds,const std::string& quality,int subtitle,bool keepVideo=false,bool recovery=false,bool retainPaused=false){
 if(item.id.empty()||changing||JF360::IsBusy())return;
 if(!recovery)playbackRecoveryUsed=false;
 Detail requested=item;seconds=JF360::ClampPlaybackTime(seconds,requested.duration);
 bool paused=retainPaused||(keepVideo&&active&&g_application.IsPaused()&&g_application.m_pPlayer&&!g_application.m_pPlayer->IsBuffering());
 videoTransition=keepVideo&&g_windowManager.GetActiveWindow()==WINDOW_FULLSCREEN_VIDEO;
 CGUIWindowHome* home=HomeWindow();if(home){home->SetProperty("jf.videoload",videoTransition);home->SetProperty("jf.playback",true);}
 if(!videoTransition)CGUITextureD3D::CaptureLoadingBackdrop();changing=true;
 std::vector<JF360::CaptionCue> requestedCaptions;bool native=subtitle>=0&&NativeTrack(requested,subtitle);
 if(native&&!LoadCaptions(requested,subtitle,requestedCaptions)){native=false;requestedCaptions.clear();JF360::CaptureLog(3,"Local caption extraction unavailable; using server subtitles");}
 int serverSubtitle=native?-1:subtitle;
 std::string q=requested.type=="Audio"?"audio":quality;if(serverSubtitle>=0&&q=="original")q="480p";
 char start[64],sub[32];_snprintf(start,sizeof(start),"%.0f",seconds*10000000);_snprintf(sub,sizeof(sub),"%d",serverSubtitle);
 std::string route="/v1/prepare.xml?id="+JF360::Encode(requested.id)+"&quality="+q+"&start="+start+"&subtitle="+sub;
 TiXmlDocument doc;std::string error;JF360::CaptureLog(2,("Prepare playback: "+requested.title+" quality="+q+" position="+Clock(seconds)).c_str());
 const DWORD prepareAt=GetTickCount();
 const bool prepared=JF360::Request(route,doc,error);
 CStdString prepareLog;
 prepareLog.Format("Media preparation %s after %lu ms",prepared?"completed":"failed",
                   static_cast<unsigned long>(GetTickCount()-prepareAt));
 JF360::CaptureLog(prepared?2:4,prepareLog.c_str());
 if(!prepared){changing=false;videoTransition=false;UpdatePosition();JF360::NoticeUI(error,"See youtube360.log in the app folder.");return;}
 const TiXmlElement* root=doc.RootElement();std::string stream=T(root,"url"),audio=T(root,"audio");JF360::Config config;JF360::Connection(config);
 bool sabr=YT360::SabrPair(stream,audio);
 if(!sabr&&(!YT360::MediaURL(stream)||(!audio.empty()&&!YT360::MediaURL(audio)))){changing=false;videoTransition=false;UpdatePosition();JF360::NoticeUI("YouTube returned an unsupported media address.");return;}
 // PlayFile sets m_bPlaybackStarting before DVDPlayer::OpenFile closes the old stream.
 // Calling StopPlaying here queues an old STOPPED event that deletes the new player.
 if(requested.type=="Audio"&&playing.type=="Audio"&&playing.id!=requested.id&&!musicGoingBack){musicHistory.push_back(playing);if(musicHistory.size()>60)musicHistory.erase(musicHistory.begin());}musicGoingBack=false;
 active=false;playing=requested;playQuality=q;playSubtitle=subtitle;playBurnSubtitle=serverSubtitle;captions.swap(requestedCaptions);captionItem=requested.id;captionTrack=native?subtitle:-1;playSession=T(root,"session");playBase=0;Prop("jf.playquality",T(root,"height")+"p");Prop("jf.qualitynotice",T(root,"notice"));
 {CSingleLock lock(logLock);lastPlayerError.clear();lastErrorTime=0;}InterlockedExchange(&pendingFailure,0);
 CFileItem file(requested.title.c_str());file.SetPath(stream.c_str());file.m_bIsFolder=false;file.SetProperty("jellyfin360",true);if(!audio.empty())file.SetProperty("youtube360.audio",audio.c_str());
 if(requested.type=="Audio"){file.SetMimeType("audio/mpeg");file.GetMusicInfoTag()->SetTitle(requested.title.c_str());file.GetMusicInfoTag()->SetArtist(requested.artist.c_str());file.GetMusicInfoTag()->SetAlbum(requested.album.c_str());file.GetMusicInfoTag()->SetDuration((int)requested.duration);file.GetMusicInfoTag()->SetLoaded();file.SetThumbnailImage(requested.poster.c_str());}
 else{file.GetVideoInfoTag()->m_strTitle=requested.title.c_str();file.GetVideoInfoTag()->m_strPlot=requested.plot.c_str();}
 if(sabr)playBase=std::atof(T(root,"startseconds").c_str());
 file.SetMimeType("video/mp4");file.m_lStartOffset=sabr?0:(long)(seconds*75);
 JF360::Busy(true,videoTransition?"Buffering...":"Loading video",25);
 playbackBuffering=false;
 playOpenedAt=GetTickCount();
 recoveryPosition=seconds;
 const bool ok=g_application.PlayFile(file);
 CStdString openLog;
 openLog.Format("Player open %s after %lu ms",ok?"completed":"failed",
                static_cast<unsigned long>(GetTickCount()-playOpenedAt));
 JF360::CaptureLog(ok?2:4,openLog.c_str());
 JF360::Busy(false);active=ok;changing=false;videoTransition=false;
 if(!ok&&!audio.empty()&&!recovery&&q=="original"){JF360::CaptureLog(3,"Adaptive playback did not open. Retrying the combined 720p path once.");Play(requested,seconds,"720p",subtitle,false,true,paused);return;}
 if(ok&&paused&&g_application.m_pPlayer)g_application.m_pPlayer->Pause();
 if(ok){playOpenedAt=GetTickCount();if(!keepVideo)ratingUntil=GetTickCount()+7000;if(requested.type=="Audio"){musicOpen=true;g_windowManager.ActivateWindow(WINDOW_HOME);}else musicOpen=false;}
 UpdatePosition();JF360::CaptureLog(ok?2:4,(std::string("Playback replacement ")+(ok?"opened at ":"failed at ")+Clock(seconds)).c_str());
 if(!ok&&requested.type!="Audio"&&!playbackRecoveryUsed&&q=="original"){
  playbackRecoveryUsed=true;JF360::CaptureLog(3,"Video open failed; retrying once with compatibility quality");
  Play(requested,seconds,q=="original"?"480p":"360p",subtitle,keepVideo,true,paused);return;
 }
 if(!ok){TiXmlDocument failure;std::string why;if(JF360::Request("/v1/session.xml?session="+JF360::Encode(playSession),failure,why))why=T(failure.RootElement(),"error");if(why.empty()){CSingleLock lock(logLock);why=lastPlayerError.empty()?"The native player could not open this YouTube stream.":lastPlayerError;}JF360::CaptureLog(4,(std::string("Playback failure reason: ")+why).c_str());JF360::NoticeUI(why.substr(0,190),"Debug log: youtube360.log beside default.xex");}
}
void SeekAbsolute(double target,bool remote=false){
 if(!active||changing||JF360::IsBusy())return;target=JF360::ClampPlaybackTime(target,playing.duration);
 if(!remote&&g_application.m_pPlayer&&g_application.m_pPlayer->SeekReplay((int64_t)((target-playBase)*1000))){JF360::CaptureLog(2,("Cached seek requested at "+Clock(target)).c_str());return;}
 if(g_application.m_pPlayer&&g_application.m_pPlayer->CanSeek()){
  g_application.SeekTime(target);JF360::CaptureLog(2,("Original-file seek to "+Clock(target)).c_str());return;
 }
 Play(playing,target,playQuality,playSubtitle,true);
}
void Seek(double change){
 if(!active||changing||JF360::IsBusy())return;
 double at=Position(),target=JF360::ClampPlaybackTime(at+change,playing.duration);if(target==at)return;
 bool feedback=playing.type!="Audio";
 if(feedback){seekFeedback.Show(change<0?-1:1,GetTickCount());UpdateSeekFeedback();}
 SeekAbsolute(target);
 // A server fallback may run its render loop while opening. Keep the brief
 // acknowledgement visible when the replacement has actually opened too.
 if(feedback&&active){seekFeedback.Show(change<0?-1:1,GetTickCount());UpdateSeekFeedback();}
}
void Quality(bool restart){
 const struct { const char* key; const char* label; } modes[]={
  {"360p","Up to 360p"},
  {"480p","Up to 480p"},
  {"720p","720p HD, report if unavailable"},
  {"1080p","1080p HD / 30 fps, report if unavailable"},
  {"original","Best available, up to 1080p / 30 fps"},
  {"direct-mp4","Direct MP4 (up to 360p)"}
 };
 const int modeCount=sizeof(modes)/sizeof(modes[0]);
 std::vector<std::string> labels;
 int initial=2;
 for(int i=0;i<modeCount;++i){
  labels.push_back(modes[i].label);
  if(prefs.quality==modes[i].key)initial=i;
 }
 std::string heading="Quality - now "+std::string(HomeWindow()->GetProperty("jf.playquality").c_str());
 const int choice=restart?CompactSelect(heading.c_str(),labels,initial):Select("Playback quality",labels);
 if(choice<0||choice>=modeCount)return;
 const bool changed=prefs.quality!=modes[choice].key;
 prefs.quality=modes[choice].key;
 prefs.Save();
 if(restart&&active&&changed){double at=Position();Play(playing,at,prefs.quality,playSubtitle,true);}
}
void Subtitles(bool restart){
 Detail& d=restart?playing:detail;int initial=0;for(size_t i=0;i<d.subIds.size();i++)if(d.subIds[i]==playSubtitle)initial=(int)i;
 std::vector<std::string> labels=d.subLabels;labels.push_back("Subtitle appearance...");int selected=restart?CompactSelect("Subtitles",labels,initial):Select("Subtitles",labels);
 if(selected==(int)d.subIds.size()){CaptionStyle();return;}if(selected<0||selected>=(int)d.subIds.size())return;
 int value=d.subIds[selected];if(restart&&active){if(value==playSubtitle)return;
  if(playBurnSubtitle<0&&(value<0||NativeTrack(d,value))){std::vector<JF360::CaptionCue> next;if(value>=0&&!LoadCaptions(d,value,next)){Play(playing,Position(),playQuality,value,true);return;}captions.swap(next);captionItem=d.id;captionTrack=value;playSubtitle=value;UpdatePosition();return;}
  double at=Position();Play(playing,at,playQuality,value,true);
 }else playSubtitle=value;
}
void Next(){if(playing.next.empty()){JF360::NoticeUI("No next episode is available for this title.");return;}Detail next;if(ReadDetail(playing.next,next))Play(next,next.resume,prefs.quality,-1);}
void StopPlayback(){InterlockedExchange(&pendingNext,0);musicOpen=false;active=false;ratingUntil=0;seekFeedback.Clear();UpdatePosition();g_application.StopPlaying();}
#include "YouTubeComments.inc"
class PlayerDialog:public CGUIDialog {
 JF360::PlaybackTimeline timeline;DWORD m_touched;
 void CommitSeek(){double target=timeline.Commit();Close(true);SeekAbsolute(target);}
public:PlayerDialog():CGUIDialog(CONTROLS_WINDOW,"JellyfinControls.xml"),m_touched(0){}
 virtual bool OnAction(const CAction& action){
  m_touched=GetTickCount();int id=action.GetID(),focus=GetFocusedControlID();
  if(focus==20){
   if(!timeline.Editing())timeline.Begin(Position(),playing.duration);
   if(id==ACTION_MOVE_LEFT||id==ACTION_MOVE_RIGHT){timeline.Move(id==ACTION_MOVE_LEFT?-10:10);return true;}
   if(id==ACTION_SCROLL_UP||id==ACTION_SCROLL_DOWN||id==ACTION_PAGE_UP||id==ACTION_PAGE_DOWN){if((id!=ACTION_SCROLL_UP&&id!=ACTION_SCROLL_DOWN)||action.GetAmount()>=0.5f)timeline.Jump(id==ACTION_SCROLL_UP||id==ACTION_PAGE_UP?-60:60,GetTickCount());return true;}
   if(id==ACTION_SELECT_ITEM){CommitSeek();return true;}
   if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){timeline.Cancel();SET_CONTROL_FOCUS(2,0);return true;}
  }
  if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){Close(true);return true;}
  if(playing.next.empty()&&((focus==3&&id==ACTION_MOVE_RIGHT)||(focus==5&&id==ACTION_MOVE_LEFT))){SET_CONTROL_FOCUS(focus==3?5:3,0);return true;}
  return CGUIDialog::OnAction(action);
 }
 virtual void FrameMove(){
  CGUIDialog::FrameMove();PollEngagement();UpdatePosition();int id=GetFocusedControlID();if(!active){Close(true);return;}if(!g_application.IsPaused()&&id!=20&&id<8&&!actionRequest.Pending()&&GetTickCount()-m_touched>6000){Close();return;}
  if(id==20&&!timeline.Editing())timeline.Begin(Position(),playing.duration);if(id!=20&&timeline.Editing())timeline.Cancel();
  CGUIControl* track=const_cast<CGUIControl*>(GetControl(20));if(track)track->SetEnabled(playing.duration>0);
  double at=timeline.Editing()?timeline.Position():Position();
  CGUIProgressControl* played=(CGUIProgressControl*)GetControl(21);CGUIProgressControl* buffered=(CGUIProgressControl*)GetControl(22);CGUIWindowHome* w=HomeWindow();
  if(played&&w)played->SetPercentage((float)(100*YT360::PlayerLayout::Fraction(at,playing.duration)));if(buffered&&w)buffered->SetPercentage((float)w->GetPropertyInt("jf.bufferpercent"));
  CGUIControl* knob=const_cast<CGUIControl*>(GetControl(24));if(knob){float size=id==20?20.0f:14.0f;knob->SetWidth(size);knob->SetHeight(size);knob->SetPosition(YT360::PlayerLayout::KnobX(at,playing.duration,size),YT360::PlayerLayout::TimelineTop+2.5f-size/2);}
  for(int n=0;n<64;n++){CGUIControl* marker=const_cast<CGUIControl*>(GetControl(30+n));if(marker){bool show=n<(int)playing.chapters.size()&&playing.duration>0;marker->SetVisible(show);if(show)marker->SetPosition(YT360::PlayerLayout::MarkerX(playing.chapters[n],playing.duration),YT360::PlayerLayout::TimelineTop-8);}}
  Prop("jf.currenttime",Clock(at));Prop("jf.playelapsed",Clock(at));Prop("jf.chapter",ChapterAt(at));
 }
 virtual bool OnMessage(CGUIMessage& m){
  if(m.GetMessage()==GUI_MSG_WINDOW_INIT){timeline.Cancel();m_touched=GetTickCount();if(!votesRequest.Pending())FetchVotes();bool result=CGUIDialog::OnMessage(m);SET_CONTROL_FOCUS(focusTimeline?20:2,0);focusTimeline=false;return result;}
  if(m.GetMessage()==GUI_MSG_CLICKED){int id=m.GetSenderId();if(id==20&&m.GetParam1()==ACTION_SELECT_ITEM){if(!timeline.Editing())timeline.Begin(Position(),playing.duration);CommitSeek();return true;}
   if(id>=8&&id<=10){EngagementClick(id);return true;}
   if(id>=1&&id<=7){if(id==7){Close(true);ShowComments();return true;}if(id==2&&g_application.m_pPlayer)g_application.m_pPlayer->Pause();else if(id==1){Close(true);Seek(-10);}else if(id==3){Close(true);Seek(10);}else if(id==4&&!playing.next.empty()){Close(true);Next();}else if(id==5){Close(true);Quality(true);}else if(id==6){Close(true);Subtitles(true);}return true;}
  }return CGUIDialog::OnMessage(m);
 }
};
std::vector<Detail> musicHistory;bool musicGoingBack=false;
void CycleMusicView(){static DWORD next=0;DWORD now=GetTickCount();if(next&&(LONG)(now-next)<0)return;next=now+450;prefs.musicView=prefs.musicView=="cover"?"split":prefs.musicView=="split"?"backdrop":"cover";prefs.Save();}
class MusicWindow:public CGUIWindow {
 JF360::PlaybackTimeline timeline;
 void Commit(){double target=timeline.Commit();SET_CONTROL_FOCUS(2,0);SeekAbsolute(target);}
public:MusicWindow():CGUIWindow(MUSIC_WINDOW,"JellyfinMusic.xml"){}
 virtual bool OnAction(const CAction& action){int id=action.GetID();
  if(id==ACTION_CONTEXT_MENU||action.GetButtonCode()==KEY_BUTTON_Y){CycleMusicView();return true;}
  if(GetFocusedControlID()==20){if(!timeline.Editing())timeline.Begin(Position(),playing.duration);if(id==ACTION_MOVE_LEFT||id==ACTION_MOVE_RIGHT){timeline.Move(id==ACTION_MOVE_LEFT?-10:10);return true;}if(id==ACTION_SELECT_ITEM){Commit();return true;}if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){timeline.Cancel();SET_CONTROL_FOCUS(2,0);return true;}}
  if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){StopPlayback();g_windowManager.ActivateWindow(WINDOW_HOME);return true;}
  if(id==ACTION_MOVE_RIGHT&&GetFocusedControlID()==2&&playing.next.empty()){SET_CONTROL_FOCUS(7,0);return true;}
  if(id==ACTION_MOVE_LEFT&&GetFocusedControlID()==7&&playing.next.empty()){SET_CONTROL_FOCUS(2,0);return true;}
  if(id==ACTION_PAUSE&&g_application.m_pPlayer){g_application.m_pPlayer->Pause();return true;}
  return CGUIWindow::OnAction(action);
 }
 virtual bool OnMessage(CGUIMessage& m){if(m.GetMessage()==GUI_MSG_WINDOW_INIT){timeline.Cancel();bool result=CGUIWindow::OnMessage(m);SET_CONTROL_FOCUS(2,0);return result;}
  if(m.GetMessage()==GUI_MSG_CLICKED){int id=m.GetSenderId();if(id==7){CycleMusicView();return true;}if(id==2&&g_application.m_pPlayer)g_application.m_pPlayer->Pause();else if(id==1){if(Position()>3||musicHistory.empty())SeekAbsolute(0);else{Detail previous=musicHistory.back();musicHistory.pop_back();musicGoingBack=true;Play(previous,0,prefs.quality,-1);}}else if(id==3&&!playing.next.empty())Next();else if(id==20)Commit();return true;}return CGUIWindow::OnMessage(m);}
 virtual void FrameMove(){CGUIWindow::FrameMove();if(JF360::IsBusy()||changing)return;JF360::CheckPlaybackError();UpdatePosition();if(!active&&!changing){g_windowManager.ActivateWindow(WINDOW_HOME);return;}if(GetFocusedControlID()!=20)timeline.Cancel();else if(!timeline.Editing())timeline.Begin(Position(),playing.duration);
  double at=timeline.Editing()?timeline.Position():Position();Prop("jf.currenttime",Clock(at));CGUIProgressControl* progress=(CGUIProgressControl*)GetControl(21);if(progress)progress->SetPercentage((float)(playing.duration>0?at*100/playing.duration:0));CGUIControl* track=const_cast<CGUIControl*>(GetControl(20));if(track)track->SetEnabled(playing.duration>0);
 }
};
class DebugDialog:public CGUIDialog {
public:DebugDialog():CGUIDialog(DEBUG_WINDOW,"JellyfinDebug.xml"){m_renderOrder=100;}
 virtual bool OnAction(const CAction&){return false;}
 virtual void FrameMove(){
  CGUIDialog::FrameMove();std::string text="Selected: "+std::string(HomeWindow()->GetProperty("jf.playquality").c_str())+"   Requested: "+prefs.quality+"\n"+YT360Native::DebugState()+"\n";
  if(active&&g_application.m_pPlayer){CStdString decoder;g_application.m_pPlayer->GetVideoInfo(decoder);text+="Decoder: "+std::string(decoder.c_str())+"\n";}
  {CSingleLock lock(logLock);for(size_t n=0;n<debugLines.size();n++)text+=debugLines[n]+"\n";}Prop("jf.debugtext",text);
 }

};
CGUISound introSound;
bool LocalAsset(const std::string& path,bool gif,unsigned& duration){XFILE::CFile f;if(!f.Open(path.c_str(),READ_NO_CACHE))return false;__int64 length=f.GetLength();if(length<=0||length>(gif?4:2)*1024*1024)return false;std::vector<unsigned char> bytes((size_t)length);size_t at=0;while(at<bytes.size()){unsigned n=f.Read(&bytes[at],bytes.size()-at);if(!n)return false;at+=n;}return gif?JF360::IntroGif(&bytes[0],bytes.size(),duration):JF360::IntroWav(&bytes[0],bytes.size(),&duration);}
void Sound(const char* name){if(!prefs.introEnabled)return;std::string path=std::string("D:\\theme\\")+name;unsigned ignored=0;if(!LocalAsset(path,false,ignored))return;if(introSound.Load(path.c_str(),0))introSound.Play();}
class IntroDialog:public CGUIDialog {
 DWORD started;unsigned duration;
public:IntroDialog():CGUIDialog(INTRO_WINDOW,"JellyfinIntro.xml"),started(0),duration(650){}
 void Run(){unsigned ms=0;bool custom=prefs.introEnabled&&LocalAsset("D:\\theme\\intro.gif",true,ms);duration=custom?ms:650;unsigned soundMs=0;if(prefs.introEnabled&&LocalAsset("D:\\theme\\transition.wav",false,soundMs))duration=max(duration,soundMs);Prop("jf.introimage",custom?"D:\\theme\\intro.gif":"");Prop("jf.customintro",custom?"true":"false");started=GetTickCount();introRunning=true;Sound("transition.wav");DoModal();introSound.Stop();introRunning=false;}
 virtual bool OnAction(const CAction& action){if(action.GetID()==ACTION_SELECT_ITEM||action.GetID()==ACTION_NAV_BACK||action.GetID()==ACTION_PREVIOUS_MENU){Close();return true;}return true;}
 virtual void FrameMove(){CGUIDialog::FrameMove();if(GetTickCount()-started>=duration)Close();}
};
void ImportAsset(bool gif,bool transition=false){VECSOURCES drives;g_mediaManager.GetLocalDrives(drives);CStdString selected="D:\\";if(!CGUIDialogFileBrowser::ShowAndGetFile(drives,gif?".gif":".wav",gif?"Choose transition animation":"Choose intro sound",selected))return;
 unsigned duration=0;if(!LocalAsset(selected.c_str(),gif,duration)){JF360::NoticeUI(gif?"Use a GIF up to 640 x 360, 30 frames, 10 seconds and 4 MB.":"Use a PCM WAV, mono/stereo, 8/16-bit, 8-48 kHz, up to 10 seconds and 2 MB.");return;}
 CreateDirectoryA("D:\\theme",NULL);std::string target=gif?"D:\\theme\\intro.gif":transition?"D:\\theme\\transition.wav":"D:\\theme\\startup.wav";if(selected!=target.c_str()){
  std::string temp=target+".tmp";if(!XFILE::CFile::Cache(selected,temp.c_str())){JF360::NoticeUI("Could not copy the intro file.","Check that the app folder is writable.");return;}
  if(!MoveFileExA(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING)){DeleteFileA(temp.c_str());JF360::NoticeUI("Could not install the intro file.");return;}
 }
 prefs.introEnabled=true;prefs.Save();JF360::NoticeUI("Intro file saved.","It will be used at the next app launch or server selection.");
}
void Populate(const std::vector<JF360::Item>& data,CFileItemList* list){list->Clear();for(size_t i=0;i<data.size();i++){const JF360::Item& a=data[i];CFileItemPtr p(new CFileItem(a.label.c_str()));p->SetPath(a.path.c_str());p->SetThumbnailImage(a.thumb.c_str());p->m_bIsFolder=a.folder;p->SetProperty("jf.id",a.id.c_str());p->SetProperty("jf.type",a.type.c_str());p->SetProperty("jf.backdrop",a.backdrop.c_str());p->SetProperty("jf.plot",a.plot.c_str());p->SetProperty("jf.resume",atof(a.resume.c_str())/10000000.0);p->SetProperty("jf.meta",(std::string(atoi(a.runtime.c_str())>0?a.runtime+" min   ":"")+a.rating+"   "+a.genres).c_str());p->SetProperty("jf.credits",a.credits.c_str());p->SetProperty("jf.series",a.series.c_str());p->GetVideoInfoTag()->m_strTitle=a.title.c_str();list->Add(p);}}
bool ParseList(const TiXmlElement* root,CFileItemList* list){JF360::Config c;if(!JF360::Connection(c))return false;TiXmlPrinter p;root->Accept(&p);std::vector<JF360::Item> entries;std::string error;if(!JF360::ParseDirectory(p.CStr(),c,entries,error)){JF360::NoticeUI(error);return false;}Populate(entries,list);return true;}
}

namespace JF360 {
void NoticeUI(const std::string& message,const std::string& info){CGUIDialogOK* d=(CGUIDialogOK*)g_windowManager.GetWindow(WINDOW_DIALOG_OK);if(!d)return;d->SetHeading(std::string("YouTube360"));d->SetLine(0,message);d->SetLine(1,info);d->SetLine(2,std::string(""));d->DoModal();}
bool IsBusy(){return busy;}
void Busy(bool value,const char* phase,int progress){if(value&&!busy&&!changing)CGUITextureD3D::CaptureLoadingBackdrop();busy=value;if(value&&(changing||active))Prop("jf.videorequest","1");Prop("jf.phase",phase);CGUIWindowHome* home=HomeWindow();if(home)home->SetProperty("jf.progress",progress);if(value){if(!g_windowManager.GetWindow(WAIT_WINDOW))g_windowManager.Add(new WaitDialog());((CGUIDialog*)g_windowManager.GetWindow(WAIT_WINDOW))->Show();}else{CGUIDialog* d=(CGUIDialog*)g_windowManager.GetWindow(WAIT_WINDOW);if(d)d->Close(true);}}
bool Request(const std::string& route,TiXmlDocument& doc,std::string& error){Config config;if(!Connection(config)){error="Initialize the standalone client first.";return false;}FetchJob job;job.timeout=route.find("prepare")!=std::string::npos?90:45;job.url=config.bridge+route+(route.find('?')==std::string::npos?"?":"&")+"key="+Encode(config.key);CaptureLog(1,("Request "+Redact(route)).c_str());Prop("jf.videorequest",(active||route.find("prepare")!=std::string::npos||route.find("details.xml")!=std::string::npos)?"1":"0");Busy(true,route.find("prepare")!=std::string::npos?(videoTransition?"Buffering...":"Loading video"):"Loading YouTube",5);HANDLE thread=CreateThread(NULL,0,Fetch,&job,0,NULL);if(!thread){Busy(false);error="Could not start network request.";return false;}blockingJob=&job;while(WaitForSingleObject(thread,10)==WAIT_TIMEOUT){CGUIWindowHome* w=HomeWindow();if(w)w->SetProperty("jf.progress",(int)job.percent);CTimeUtils::UpdateFrameTime();g_windowManager.ProcessRenderLoop(true);}CloseHandle(thread);blockingJob=NULL;Busy(false);char diagnostic[256];_snprintf(diagnostic,sizeof(diagnostic),"Request result: HTTP %ld, curl %d, %lu ms, %u bytes",job.status,(int)job.result,job.elapsed,(unsigned int)job.response.size());CaptureLog(job.ok?1:4,diagnostic);
 if(!job.ok){
  if(job.result!=CURLE_OK)error="YouTube request: "+Redact(job.failure).substr(0,150);
  else if(job.status==404)error="This standalone feature is unavailable.";
  else if(job.status!=200){char code[32];_snprintf(code,sizeof(code),"HTTP %ld: ",job.status);error=std::string(code)+Redact(job.response).substr(0,140);}
  else error="The standalone client returned an empty metadata response.";
  CaptureLog(4,error.c_str());return false;
 }if(job.response.find("<!DOCTYPE")!=std::string::npos||job.response.find("<!ENTITY")!=std::string::npos){error="The standalone client returned unsupported XML.";return false;}doc.Parse(job.response.c_str());if(doc.Error()){error="The standalone client returned invalid metadata. The standalone metadata response was invalid.";return false;}return true;}
bool ActivePlayback(){return active;}
bool LocalCaptions(){return active&&captionTrack>=0;}
bool RatingOverlay(){return active&&playing.type!="Audio"&&!playing.rating.empty()&&(LONG)(ratingUntil+450-GetTickCount())>0;}
bool SeekOverlay(){return active&&playing.type!="Audio"&&seekFeedback.RenderNeeded(GetTickCount());}
void UpdateTimedText(){
 UpdateSeekFeedback();Prop("jf.caption",active?JF360::CaptionAt(captions,Position()):"");
 if(active&&!changing&&g_application.m_pPlayer&&g_application.m_pPlayer->CanSeek()){
  double target=YT360Native::SponsorTarget(Position());
  if(target>=0){g_application.SeekTime(target);JF360::CaptureLog(2,"SponsorBlock requested a segment skip");}
 }else if(!active)YT360Native::ResetSponsor();
}
void ReplaySeekFailed(const std::string& path,double seconds){CSingleLock lock(logLock);failedReplayPath=path;failedReplayAt=seconds;InterlockedExchange(&failedReplay,1);}
bool ObserveInput(int action){if(action==ACTION_NONE)return false;bool wake=pausedIdle.Input(GetTickCount());if(wake){CGUIDialog* d=(CGUIDialog*)g_windowManager.GetWindow(ART_WINDOW);if(d)d->Close();}return wake;}
static void TracePlaybackBuffering(){
 IPlayer* player=g_application.m_pPlayer;
 if(!active||changing||playing.type=="Audio"||!player){
  playbackBuffering=false;
  return;
 }
 const bool buffering=player->IsBuffering();
 if(!buffering&&player->IsPaused()){
  playbackBuffering=false;
  return;
 }
 if(buffering==playbackBuffering)return;
 playbackBuffering=buffering;

 const DWORD now=GetTickCount();
 CStdString event;
 if(buffering){
  playbackBufferingAt=now;
  event.Format("Playback buffering at %.1f s",Position());
 }else{
  event.Format("Playback resumed after %lu ms at %.1f s",
               static_cast<unsigned long>(now-playbackBufferingAt),Position());
 }
 double queued=0;
 if(player->GetBufferedSeconds(queued))event.AppendFormat("; %.2f s queued",queued);
 CStdString decoder;
 player->GetVideoInfo(decoder);
 decoder.Replace("\n"," ");
 event.AppendFormat("; decoder %s",decoder.c_str());
 CaptureLog(2,event.c_str());
}
void UpdatePlaybackUI(){
 PollEngagement();UpdatePosition();TracePlaybackBuffering();
 if(prefs.debugOverlay){if(!g_windowManager.GetWindow(DEBUG_WINDOW))g_windowManager.Add(new DebugDialog());CGUIDialog* debug=(CGUIDialog*)g_windowManager.GetWindow(DEBUG_WINDOW);if(!debug->IsDialogRunning())debug->Show();}else{CGUIDialog* debug=(CGUIDialog*)g_windowManager.GetWindow(DEBUG_WINDOW);if(debug)debug->Close(true);}
 if(musicOpen&&active&&playing.type=="Audio"&&!changing){musicOpen=false;if(!g_windowManager.GetWindow(MUSIC_WINDOW))g_windowManager.Add(new MusicWindow());g_windowManager.ActivateWindow(MUSIC_WINDOW);}
 bool paused=active&&!busy&&!changing&&g_application.IsPaused()&&g_application.m_pPlayer&&!g_application.m_pPlayer->IsBuffering();
 if(pausedIdle.Update(paused&&prefs.pauseMinutes>0,GetTickCount(),prefs.pauseMinutes*60000)){
  if(showcase.empty()&&!playing.id.empty())showcase.push_back(playing);
  if(!g_windowManager.GetWindow(ART_WINDOW))g_windowManager.Add(new ArtworkDialog());
  CGUIDialog* art=(CGUIDialog*)g_windowManager.GetWindow(ART_WINDOW);
  if(!art->IsDialogRunning()){const int dialogs[]={CONTROLS_WINDOW,OPTIONS_WINDOW,STYLE_WINDOW};for(int n=0;n<3;n++){CGUIDialog* d=(CGUIDialog*)g_windowManager.GetWindow(dialogs[n]);if(d)d->Close(true);}art->Show();}
 }else{CGUIDialog* art=(CGUIDialog*)g_windowManager.GetWindow(ART_WINDOW);if(art&&art->IsDialogRunning())art->Close();}
}
void Controls(){if(!active)return;if(playing.type=="Audio"){musicOpen=true;return;}if(!g_windowManager.GetWindow(CONTROLS_WINDOW))g_windowManager.Add(new PlayerDialog());((CGUIDialog*)g_windowManager.GetWindow(CONTROLS_WINDOW))->DoModal();}
bool PlaybackAction(int action){if(!active)return false;if(action==ACTION_STOP||action==ACTION_NAV_BACK||action==ACTION_PREVIOUS_MENU){active=false;UpdatePosition();g_application.StopPlaying();return true;}if(action==ACTION_SHOW_OSD||action==ACTION_CONTEXT_MENU||action==ACTION_MOVE_UP||action==ACTION_MOVE_DOWN){Controls();return true;}if(action==ACTION_STEP_BACK||action==ACTION_SMALL_STEP_BACK){Seek(-10);return true;}if(action==ACTION_STEP_FORWARD){Seek(10);return true;}if(action==ACTION_BIG_STEP_BACK){Seek(-10);return true;}if(action==ACTION_BIG_STEP_FORWARD){Seek(10);return true;}if(action==ACTION_ANALOG_SEEK_FORWARD||action==ACTION_ANALOG_SEEK_BACK){focusTimeline=true;Controls();return true;}if(action==ACTION_NEXT_ITEM){Next();return true;}return false;}
void PlaybackEnded(bool ended){if(!changing&&active){active=false;{CSingleLock lock(logLock);if(!ended&&lastErrorTime&&GetTickCount()-lastErrorTime<5000)InterlockedExchange(&pendingFailure,1);}if(ended&&playing.type=="Audio"&&!playing.next.empty())InterlockedExchange(&pendingNext,1);musicOpen=false;CaptureLog(2,ended?"Playback ended":"Playback stopped");}}
void CheckPlaybackError(){if(!changing&&InterlockedCompareExchange(&pendingNext,0,1)==1){Next();}if(InterlockedExchange(&failedReplay,0)){std::string path;double seconds;{CSingleLock lock(logLock);path=failedReplayPath;seconds=failedReplayAt;}if(active&&JF360::Query(path,"session")==playSession)SeekAbsolute(playBase+seconds,true);}if(InterlockedExchange(&pendingFailure,0)){
 if(!changing&&!active&&playing.type!="Audio"&&!playbackRecoveryUsed&&playQuality=="original"&&GetTickCount()-playOpenedAt<15000){
  playbackRecoveryUsed=true;Detail retry=playing;double at=recoveryPosition;std::string q=(playQuality=="original"||playQuality=="1080p")?"720p":"360p";
  CaptureLog(3,"Decoder stopped during startup; retrying compatibility quality once");Play(retry,at,q,playSubtitle,false,true);return;
 }
 std::string reason;{CSingleLock lock(logLock);reason=lastPlayerError;}if(!reason.empty())NoticeUI(reason.substr(0,190),"Debug log: youtube360.log in the app folder.");}}
void CaptureLog(int level,const char* message){if(level==0)return;std::string clean=Redact(message?message:"");CSingleLock lock(logLock);std::string tail=clean.substr(0,68);for(size_t n=0;n<tail.size();n++)if(tail[n]=='['||tail[n]==']'||tail[n]=='\n'||tail[n]=='\r')tail[n]=' ';debugLines.push_back(tail);if(debugLines.size()>6)debugLines.erase(debugLines.begin());if(level>=4&&clean.find("Creating XAudio2 Audio Renderer")==std::string::npos&&clean.find("Got MSGQ_ABORT")==std::string::npos&&clean.find("texture")==std::string::npos&&clean.find("/v1/image/")==std::string::npos){lastPlayerError=clean;lastErrorTime=GetTickCount();}FILE* check=fopen("D:\\youtube360.log","rb");if(check){fseek(check,0,SEEK_END);long size=ftell(check);fclose(check);if(size>2*1024*1024){DeleteFileA("D:\\youtube360.previous.log");MoveFileA("D:\\youtube360.log","D:\\youtube360.previous.log");}}FILE* f=fopen("D:\\youtube360.log","ab");if(f){fprintf(f,"%lu [%d] %s\n",GetTickCount(),level,clean.c_str());fclose(f);}}
}

CGUIWindowHome::CGUIWindowHome():CGUIWindow(WINDOW_HOME,"Home.xml"),m_started(false),m_browserId(610),m_pendingFocus(0),m_homeFocus(602),m_backdropDue(0),m_creditLine(0){m_loadOnDemand=false;for(int i=0;i<5;i++)m_rows[i]=new CFileItemList();m_browser=new CFileItemList();}
CGUIWindowHome::~CGUIWindowHome(){CancelSearch();if(brandingThread){InterlockedExchange(&brandingJob->cancel,1);WaitForSingleObject(brandingThread,INFINITE);CloseHandle(brandingThread);delete brandingJob;}for(int i=0;i<5;i++)delete m_rows[i];delete m_browser;}
void CGUIWindowHome::Mode(const char* mode,int focus){if(std::string(mode)!="search"&&searchJob)InterlockedExchange(&searchJob->cancel,1);if(std::string(mode)!="channel")CloseChannelSubscription();if(m_mode=="connect"&&std::string(mode)!="connect"&&std::string(mode)!="channel")subscriptionReturnPath.clear();m_mode=mode;SetProperty("jf.mode",mode);m_focusPath.clear();m_pendingBackdrop.clear();m_backdropDue=0;SetProperty("jf.herochanging",false);m_pendingFocus=focus;}

void CGUIWindowHome::OnInitWindow(){
 CGUIWindow::OnInitWindow();
 if(!m_started){
  m_started=true;YT360Native::Initialize();prefs.Load();YT360::InitializeUpdates();
  JF360::CaptureLog(2,"YouTube360 " YT360_VERSION " started with verified HTTPS");
  JF360::CaptureLog(2,curl_version());
  SetProperty("jf.homeerror","");SetProperty("jf.homeloading",true);
  Mode("home",101);startupPending=true;startupAt=GetTickCount();
 }else prefs.Apply();
}
void CGUIWindowHome::Connect(bool beginSignIn){
 if(searchJob)InterlockedExchange(&searchJob->cancel,1);
 JF360::CaptureLog(2,"Account screen opened");
 YT360Native::RefreshAccount();SetProperty("jf.server","YouTube");SetProperty("jf.backdrop","");Mode("connect",1002);
 if(beginSignIn&&GetProperty("jf.googleconfigured")=="true"&&GetProperty("jf.googleconnected")!="true")YT360Native::SignIn();
}
void CGUIWindowHome::PollBranding(){if(!brandingJob||!brandingJob->done)return;
 JF360::Config c;bool same=JF360::Connection(c)&&brandingJob->url.compare(0,c.bridge.size()+1,c.bridge+"/")==0;
 std::string next;int stage=brandingStage;
 if(same&&stage<2){
  std::string name,art;
  if(brandingJob->ok){TiXmlDocument doc;doc.Parse(brandingJob->response.c_str());const TiXmlElement* r=doc.RootElement();
   if(!doc.Error()&&r){name=T(r,"server");
    if(stage==0&&std::string(r->Value())=="branding")art=T(r,"backdrop");
    else if(stage==1&&std::string(r->Value())=="home"){
     const TiXmlElement* slides=r->FirstChildElement("showcase");
     for(const TiXmlElement* e=slides?slides->FirstChildElement("slide"):NULL;e&&art.empty();e=e->NextSiblingElement("slide"))art=T(e,"backdrop");
    }
   }
  }
  if(!name.empty()){prefs.savedBridge=c.bridge;prefs.savedName=name.substr(0,120);
   if(m_mode=="connect"){SetProperty("jf.server",prefs.savedName.c_str());SetProperty("jf.savedlabel",(std::string("Continue on ")+prefs.savedName).c_str());}}
  if(art.compare(0,c.bridge.size()+1,c.bridge+"/")!=0)art.clear();
  if(!art.empty()){prefs.savedArtwork=art;next=art;brandingStage=2;
   if(m_mode=="connect"&&!XFILE::CFile::Exists("D:\\jf-server-background.jpg"))SetProperty("jf.backdrop",art.c_str());}
  else if(stage==0){next=c.bridge+"/v1/home.xml?key="+JF360::Encode(c.key);brandingStage=1;}
  if(!name.empty())prefs.Save();
 }else if(same&&stage==2&&brandingJob->ok){
  const std::string& bytes=brandingJob->response;
  bool jpeg=bytes.size()>3&&(unsigned char)bytes[0]==255&&(unsigned char)bytes[1]==216;
  bool png=bytes.size()>8&&bytes.compare(0,8,"\x89PNG\r\n\x1a\n",8)==0;
  if(jpeg||png){FILE* f=fopen("D:\\jf-server-background.tmp","wb");bool ok=false;
   if(f){ok=fwrite(bytes.data(),1,bytes.size(),f)==bytes.size();if(fclose(f))ok=false;}
   if(ok&&MoveFileExA("D:\\jf-server-background.tmp","D:\\jf-server-background.jpg",MOVEFILE_REPLACE_EXISTING)){
    if(m_mode=="connect")SetProperty("jf.backdrop","D:\\jf-server-background.jpg");
   }else DeleteFileA("D:\\jf-server-background.tmp");
  }
 }
 CloseHandle(brandingThread);brandingThread=NULL;delete brandingJob;brandingJob=NULL;
 if(!next.empty()){
  brandingJob=new FetchJob();brandingJob->timeout=12;brandingJob->url=next;
  brandingThread=CreateThread(NULL,0,Fetch,brandingJob,0,NULL);
  if(!brandingThread){delete brandingJob;brandingJob=NULL;}
 }
}

void CGUIWindowHome::StartHome(){Home();}
void CGUIWindowHome::Bind(int id,CFileItemList* list){std::string key=id>=600&&id<605?std::string("home")+char(id-600+'0'):id>=620&&id<=623?std::string("library")+char(id-620+'0'):m_path;int selected=m_selection[key];if(selected>=list->Size())selected=0;CGUIMessage msg(GUI_MSG_LABEL_BIND,GetID(),id,selected,0,list);CGUIWindow::OnMessage(msg);}
void CGUIWindowHome::Home(const std::string& category){
 const char* defaultTitles[]={"Your library","Continue watching","Recommended","Watch history","More to watch"};
 for(int n=0;n<5;n++)SetProperty((std::string("jf.rowtitle")+char('0'+n)).c_str(),defaultTitles[n]);
 SetProperty("jf.homeheading",category.empty()?"Home":category=="music"?"Music":category=="gaming"?"Gaming":category=="news"?"News":"Live");SetProperty("jf.homecategory",category.empty()?"all":category.c_str());
 SetProperty("jf.homeerror","");SetProperty("jf.homeloading",true);Mode("home",101);
 TiXmlDocument doc;std::string error;
 bool ok=JF360::Request("/v1/home.xml"+(category.empty()?"":"?category="+JF360::Encode(category)),doc,error);
 SetProperty("jf.homeloading",false);
 const TiXmlElement* root=doc.RootElement();
 if(!ok||!root||std::string(root->Value())!="home"){
  if(error.empty())error="YouTube returned unexpected browsing data.";
  for(int n=0;n<5;n++){m_rows[n]->Clear();SetProperty((std::string("jf.row")+char('0'+n)).c_str(),false);}
  SetProperty("jf.homeerror",error.c_str());Mode("home",1101);return;
 }
 const char* kinds[]={"views","resume","movies","shows","nextup"};
 for(int n=0;n<5;n++){
  m_rows[n]->Clear();
  if(n!=0)for(const TiXmlElement* section=root->FirstChildElement("section");section;section=section->NextSiblingElement("section")){
   if(section->Attribute("id")&&std::string(section->Attribute("id"))==kinds[n]){
    const TiXmlElement* d=section->FirstChildElement("directory");if(d){ParseList(d,m_rows[n]);if(d->Attribute("title"))SetProperty((std::string("jf.rowtitle")+char('0'+n)).c_str(),d->Attribute("title"));}
   }
  }
  SetProperty((std::string("jf.row")+char('0'+n)).c_str(),m_rows[n]->Size()>0);Bind(600+n,m_rows[n]);
 }
 m_history.clear();m_path="jellyfin://home/"+category+(category.empty()?"":"/");int first=1700;
 const int order[]={602,601,603,604};for(int n=3;n>=0;n--)if(m_rows[order[n]-600]->Size()>0)first=order[n];
 if(m_homeFocus>=600&&m_homeFocus<=604&&m_rows[m_homeFocus-600]->Size()>0)first=m_homeFocus;
 if(first>=600&&first<=604)m_homeFocus=first;
 if(first==1700)SetProperty("jf.homeerror","No videos were returned. Try Search or refresh Home.");
 Mode("home",first);
}
void CGUIWindowHome::Browse(const std::string& path,bool remember){if(searchJob)InterlockedExchange(&searchJob->cancel,1);if(path=="jellyfin://library/"){Library(remember);return;}if(path=="jellyfin://root/"||path.compare(0,16,"jellyfin://home/")==0){std::string category=path=="jellyfin://root/"?"":path.substr(16);if(!category.empty()&&category[category.size()-1]=='/')category.resize(category.size()-1);Home(category);return;}if(remember&&!m_path.empty())m_history.push_back(m_path);m_path=path;size_t begin=path.find("://");size_t slash=path.find('/',begin+3);std::string kind=path.substr(begin+3,slash-begin-3);if(kind=="search"||kind=="channelsearch"){Search(path);return;}if(kind=="item"||kind=="detail"){size_t end=path.find('/',slash+1);Details(path.substr(slash+1,end-slash-1));return;}TiXmlDocument doc;std::string error;if(!JF360::Request("/v1/list.xml?path="+JF360::Encode(path),doc,error)){JF360::NoticeUI(error);return;}const TiXmlElement* r=doc.RootElement();if(!r||!ParseList(r,m_browser))return;bool wide=r->Attribute("layout")&&std::string(r->Attribute("layout"))=="landscape";bool square=r->Attribute("layout")&&std::string(r->Attribute("layout"))=="square";m_browserId=square?612:wide?611:610;SetProperty("jf.wide",wide);SetProperty("jf.square",square);SetProperty("jf.heading",r->Attribute("title")?r->Attribute("title"):"Library");SetProperty("jf.empty",m_browser->Size()==0);Bind(m_browserId,m_browser);if(r->Attribute("channel")){m_browserId=650;Bind(650,m_browser);SetProperty("jf.channelavatar",r->Attribute("avatar")?r->Attribute("avatar"):"");SetProperty("jf.channeldescription",r->Attribute("description")?r->Attribute("description"):"");Mode("channel",m_browser->Size()?m_browserId:651);OpenChannelSubscription(r->Attribute("channel"));}else Mode("browse",m_browserId);}
void CGUIWindowHome::Details(const std::string& id){if(searchJob)InterlockedExchange(&searchJob->cancel,1);if(!ReadDetail(id,detail))return;SetProperty("jf.channelid",detail.channelId.c_str());SetProperty("jf.title",detail.series.empty()?detail.title.c_str():detail.series.c_str());SetProperty("jf.plot",detail.plot.c_str());SetProperty("jf.meta",detail.meta.c_str());SetProperty("jf.detailseries",detail.series.c_str());SetProperty("jf.detailepisode",detail.episodeHeader.c_str());SetProperty("jf.credits",detail.credits.c_str());SetProperty("jf.poster",detail.poster.c_str());SetProperty("jf.backdrop",detail.backdrop.c_str());SetProperty("jf.resume",detail.resume>0);SetProperty("jf.series",detail.type=="Series");SetProperty("jf.episode",detail.type=="Episode");SetProperty("jf.playlabel",detail.type=="Series"?"Browse seasons":detail.resume>0?"Resume":"Play");playSubtitle=-1;m_creditLine=0;CGUITextBox* credits=(CGUITextBox*)GetControl(1321);if(credits)credits->Scroll(0);Mode("detail",1301);}
void CGUIWindowHome::Settings(){prefs.Apply();Mode("settings",1401);}
void CGUIWindowHome::Choose(int id){if(searchJob)InterlockedExchange(&searchJob->cancel,1);CFileItemList* list=id>=600&&id<605?m_rows[id-600]:id>=620&&id<=623?m_rows[id-620]:m_browser;CGUIBaseContainer* control=(CGUIBaseContainer*)GetControl(id);int selected=control?control->GetSelectedItem():-1;if(selected>=0&&selected<list->Size()){if(id>=600&&id<=604){m_homeFocus=id;m_selection[std::string("home")+char(id-600+'0')]=selected;}else if(id>=620&&id<=623){m_homeFocus=id;m_selection[std::string("library")+char(id-620+'0')]=selected;}else m_selection[m_path]=selected;std::string video=list->Get(selected)->GetProperty("jf.id").c_str();if(list->Get(selected)->GetProperty("jf.type")=="Movie"&&YT360::VideoID(video)){Detail item;if(ReadDetail(video,item))Play(item,item.resume,prefs.quality,-1);}else Browse(list->Get(selected)->GetPath().c_str());}}
void CGUIWindowHome::Back(){if(!m_history.empty()){std::string path=m_history.back();m_history.pop_back();Browse(path,false);}else if(m_mode=="home"){m_pendingFocus=101;}else Home();}
bool CGUIWindowHome::OnAction(const CAction& action){
 if(JF360::IsBusy())return true;int id=action.GetID();int focused=GetFocusedControlID();
 if(m_mode=="search"){
  JF360::SearchShortcut shortcut=JF360::SearchButton(action.GetButtonCode(),KEY_BUTTON_X,KEY_BUTTON_Y,KEY_BUTTON_START);
  if(shortcut==JF360::SEARCH_DELETE){SearchKey(8);return true;}if(shortcut==JF360::SEARCH_SPACE){SearchKey(' ');return true;}if(shortcut==JF360::SEARCH_RESULTS){SubmitSearch();return true;}
  if((focused==1680||focused==1681)&&id==ACTION_MOVE_DOWN){m_pendingFocus=m_browser->Size()?1510:1600;return true;}
 }
 if(m_mode=="connect"&&focused==1001&&id==ACTION_MOVE_RIGHT){m_pendingFocus=GetProperty("jf.authpending")=="1"?1005:1002;return true;}
 if(((m_mode=="home"&&focused>=600&&focused<=604)||(m_mode=="library"&&focused>=620&&focused<=623))){
  const int homeOrder[]={602,601,603,604,600},libraryOrder[]={620,621,622,623,624};const int* order=m_mode=="library"?libraryOrder:homeOrder;int row=0;while(row<5&&order[row]!=focused)row++;
  CGUIBaseContainer* c=(CGUIBaseContainer*)GetControl(focused);int selected=c?c->GetSelectedItem():0;
  if(id==ACTION_MOVE_RIGHT&&selected>=m_rows[focused>=620?focused-620:focused-600]->Size()-1)return true;
  if(id==ACTION_MOVE_LEFT&&selected<=0){m_pendingFocus=m_mode=="library"?105:101;return true;}
  if(id==ACTION_MOVE_UP||id==ACTION_MOVE_DOWN){int step=id==ACTION_MOVE_UP?-1:1;for(int next=row+step;next>=0&&next<5;next+=step)if(order[next]!=624&&m_rows[order[next]>=620?order[next]-620:order[next]-600]->Size()){m_pendingFocus=order[next];return true;}if(step<0)m_pendingFocus=m_mode=="library"?1750+row:1700;return true;}
 }
 if(m_mode=="home"&&focused>=1700&&focused<=1704&&id==ACTION_MOVE_DOWN){m_pendingFocus=GetProperty("jf.homeerror").IsEmpty()?m_homeFocus:1101;return true;}
 if(m_mode=="home"&&(focused==1201||focused==1202)&&id==ACTION_MOVE_DOWN){const int order[]={601,600,602,603,604};for(int n=0;n<5;n++)if(m_rows[order[n]-600]->Size()){m_pendingFocus=order[n];break;}return true;}
 if((id==ACTION_CONTEXT_MENU||id==ACTION_SHOW_INFO)&&((focused>=600&&focused<=604)||focused==610||focused==611||focused==612||focused==650||(focused>=620&&focused<=623)||focused==1510)){
  CFileItemList* list=focused>=600&&focused<=604?m_rows[focused-600]:focused>=620&&focused<=623?m_rows[focused-620]:m_browser;CGUIBaseContainer* container=(CGUIBaseContainer*)GetControl(focused);int selected=container?container->GetSelectedItem():-1;
  if(selected>=0&&selected<list->Size()){std::string video=list->Get(selected)->GetProperty("jf.id").c_str();if(YT360::VideoID(video))Details(video);}return true;
 }
 if(m_mode=="detail"&&focused==1322){
  CGUITextBox* credits=(CGUITextBox*)GetControl(1321);unsigned rows=credits?credits->GetScrollLimit():0;
  if(id==ACTION_MOVE_DOWN){m_creditLine=min(m_creditLine+2,rows);if(credits)credits->Scroll(m_creditLine);return true;}
  if(id==ACTION_MOVE_UP){if(m_creditLine>0){m_creditLine=m_creditLine>2?m_creditLine-2:0;if(credits)credits->Scroll(m_creditLine);}else m_pendingFocus=1301;return true;}
  if(id==ACTION_PAGE_DOWN||id==ACTION_PAGE_UP){m_creditLine=id==ACTION_PAGE_DOWN?min(m_creditLine+6,rows):m_creditLine>6?m_creditLine-6:0;if(credits)credits->Scroll(m_creditLine);return true;}
 }
 if(m_mode=="detail"&&focused==1301&&id==ACTION_MOVE_RIGHT&&(detail.resume<=0||detail.type=="Series"))return true;

 if(id==ACTION_SELECT_ITEM&&focused==1002){YT360Native::SignIn();return true;}
 if(m_mode=="search"){
  JF360::SearchShortcut shortcut=JF360::SearchButton(action.GetButtonCode(),KEY_BUTTON_X,KEY_BUTTON_Y,KEY_BUTTON_START);
  if(shortcut==JF360::SEARCH_DELETE)id=ACTION_BACKSPACE;else if(shortcut==JF360::SEARCH_SPACE)id=ACTION_SHIFT;else if(shortcut==JF360::SEARCH_RESULTS)id=ACTION_ENTER;
  if(id==ACTION_BACKSPACE){SearchKey(8);return true;}if(id==ACTION_SHIFT){SearchKey(' ');return true;}if(id==ACTION_ENTER){SubmitSearch();return true;}
  if(YT360::Keyboard::Key(focused)||focused==1640||focused==1641||focused==1642){
   if(id==ACTION_MOVE_LEFT||id==ACTION_MOVE_RIGHT||id==ACTION_MOVE_UP||id==ACTION_MOVE_DOWN){
    YT360::Keyboard::Direction d=id==ACTION_MOVE_LEFT?YT360::Keyboard::Left:id==ACTION_MOVE_RIGHT?YT360::Keyboard::Right:id==ACTION_MOVE_UP?YT360::Keyboard::Up:YT360::Keyboard::Down;
    if(YT360::Keyboard::Key(focused))keyboardFocus=focused;
    if(id==ACTION_MOVE_UP&&focused>=1600&&focused<=1609){m_pendingFocus=searchKind=="channels"?1681:1680;return true;}
    m_pendingFocus=YT360::Keyboard::Move(focused,d,m_browser->Size()>0);return true;
   }
  }
  if(focused==1510&&id==ACTION_MOVE_LEFT){CGUIBaseContainer* c=(CGUIBaseContainer*)GetControl(1510);if(!c||c->GetSelectedItem()>=0){m_pendingFocus=keyboardFocus;return true;}}
  wchar_t key=action.GetUnicode();if(key>=32&&key<127){SearchKey((char)key);return true;}
 }
 if(id==ACTION_MOVE_RIGHT&&GetFocusedControlID()>=101&&GetFocusedControlID()<=106){m_pendingFocus=m_mode=="connect"?1002:m_mode=="detail"?1301:m_mode=="settings"?1401:(m_mode=="browse"||m_mode=="channel")?m_browserId:m_mode=="search"?keyboardFocus:GetProperty("jf.homeerror").IsEmpty()?m_homeFocus:1101;return true;}
 if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){if(m_mode=="search"&&GetFocusedControlID()==1510)m_pendingFocus=keyboardFocus;else Back();return true;}
 return CGUIWindow::OnAction(action);
}
bool CGUIWindowHome::OnMessage(CGUIMessage& msg){if(msg.GetMessage()==GUI_MSG_CLICKED){if(JF360::IsBusy())return true;int id=msg.GetSenderId();if(id==651){ChannelSubscriptionClick();return true;}if((id>=600&&id<=612)||(id>=620&&id<=623)||id==650||id==1510){if(msg.GetParam1()==ACTION_SELECT_ITEM)Choose(id);return true;}if(YT360::Keyboard::Key(id)){keyboardFocus=id;SearchKey(YT360::Keyboard::Key(id));return true;}if(id==1680||id==1681){SearchKind(id==1680?"videos":"channels");return true;}if(id>=1750&&id<=1753){const char* paths[]={"history","playlists","liked","subscriptions"};if(id>1750&&GetProperty("jf.googleconnected")!="true")Connect();else Browse(std::string("jellyfin://")+paths[id-1750]+"/");return true;}if(id==1760){Connect();return true;}if(id==1640){SearchKey(' ');return true;}if(id==1641){SearchKey(8);return true;}if(id==1642){SubmitSearch();return true;}if(id==1520){Browse("jellyfin://movies/");return true;}if(id==1521){Browse("jellyfin://shows/");return true;}
 if(id==1201||id==1202){if(hero.id.empty()||hero.type=="CollectionFolder"||hero.type=="Folder"){Browse(hero.path);return true;}m_history.push_back("jellyfin://home/");if(id==1202||hero.type=="Series"){Details(hero.id);return true;}Detail item;if(ReadDetail(hero.id,item))Play(item,item.resume,prefs.quality,-1);return true;}
 if(id==1101){std::string category=GetProperty("jf.homecategory").c_str();Home(category=="all"?"":category);return true;}if(id==1102){YT360Native::TestConnection();return true;}if(id==1103){Settings();return true;}if(id==1004){YT360Native::SignOut();Connect(false);return true;}if(id==1420){ExitApp();return true;}if(id==1421){AppUpdates();return true;}if(id>=1700&&id<=1704){const char* terms[]={"","music","gaming","news","live"};Home(terms[id-1700]);return true;}if(id==1419){YT360Native::TestConnection();return true;}if(id==1417){YT360Native::SponsorSettings();return true;}if(id==1418){YT360Native::SignOut();Connect(false);return true;}if(id==1324){if(YT360::ChannelID(detail.channelId))Browse("jellyfin://channel/"+detail.channelId+"/");return true;}if(id==1323){Browse("jellyfin://suggestions/"+detail.id+"/");return true;}if(id==1416){std::vector<std::string> names;const char* labels[]={"White","YouTube red","Purple","Green","Orange","Red"};const char* colors[]={"ffffffff","ffff0033","ffaa5cc3","ff43d69a","ffffa640","ffe50914"};for(int n=0;n<6;n++)names.push_back(labels[n]);int n=Select("Selector color",names);if(n>=0&&n<6){prefs.selector=colors[n];prefs.Save();}return true;}if(id==1410){ImportAsset(false);return true;}if(id==1411){ImportAsset(true);return true;}if(id==1412){ImportAsset(false,true);return true;}if(id==1413){prefs.loadingStatus=!prefs.loadingStatus;prefs.Save();return true;}if(id==1414){prefs.debugOverlay=!prefs.debugOverlay;prefs.Save();return true;}if(id==1415){prefs.introEnabled=!prefs.introEnabled;prefs.Save();return true;}
 if(id==1408){std::vector<std::string> labels;labels.push_back("After 5 minutes paused");labels.push_back("After 10 minutes paused");labels.push_back("Off");int n=Select("Paused artwork screensaver",labels);if(n>=0&&n<3){prefs.pauseMinutes=n==0?5:n==1?10:0;prefs.Save();pausedIdle.Input(GetTickCount());}return true;}if(id==1409){CaptionStyle();return true;}
 if(id==101){Home();return true;}if(id==102){Search();return true;}if(id==103){std::string xml,error;YT360Native::Dispatch("youtube360://client/v1/auth/status",xml,error);if(xml.find("<status>authorized</status>")!=std::string::npos)Browse("jellyfin://subscriptions/");else Connect();return true;}if(id==106){Connect();return true;}if(id==104){Settings();return true;}if(id==1003){YT360Native::ConfigureGoogle();return true;}if(id==105){Library();return true;}if(id==1001){YT360Native::CancelSignIn();StartHome();return true;}if(id==1002){if(GetProperty("jf.googleconfigured")=="true")YT360Native::SignIn();else YT360Native::ConfigureGoogle();return true;}if(id==1005){YT360Native::CancelSignIn();return true;}if(id==1301){if(detail.type=="Series")Browse("jellyfin://folder/"+detail.id+"/");else Play(detail,detail.resume,prefs.quality,playSubtitle);return true;}if(id==1302){Play(detail,0,prefs.quality,playSubtitle);return true;}if(id==1401){std::vector<std::string> names;const char* a[]={"YouTube red","Purple","Green","Orange","Red","White"};const char* colors[]={"ffff0033","ffaa5cc3","ff43d69a","ffffa640","ffe50914","fff4f4f7"};for(int n=0;n<6;n++)names.push_back(a[n]);int n=Select("Accent color",names);if(n>=0&&n<6){prefs.accent=colors[n];prefs.Save();}return true;}if(id==1402){Quality(false);return true;}if(id==1407){JF360::NoticeUI("Add PNG images inside the app's theme folder.","background.png, fallback-wide.png, fallback-poster.png; optional startup.wav, transition.wav, intro.gif.");return true;}if(id==1404){JF360::CaptureLog(2,"Diagnostic log requested from settings");if(!CopyFileA("D:\\youtube360.log","D:\\youtube360-debug.log",FALSE)){JF360::NoticeUI("Could not export the log.","Check the app folder is writable.");return true;}JF360::NoticeUI("Debug log saved beside default.xex.","Upload youtube360-debug.log from your USB or app folder.");return true;}if(id==1405){YT360Native::ConfigureGoogle();return true;}if(id==1406){Connect();return true;}}
 if(msg.GetMessage()==GUI_MSG_WINDOW_INIT){bool r=CGUIWindow::OnMessage(msg);if(!msg.GetStringParam().IsEmpty())Browse(msg.GetStringParam().c_str());return r;}return CGUIWindow::OnMessage(msg);}
void CGUIWindowHome::FrameMove(){
 CGUIWindow::FrameMove();if(JF360::IsBusy())return;
 if(m_mode=="settings")SetProperty("jf.updateStatus",YT360::GetUpdateView().status.c_str());
 if(startupPending&&((g_application.getNetwork().IsAvailable()&&GetTickCount()-startupAt>600)||GetTickCount()-startupAt>10000)){startupPending=false;Home();return;}
 int id=GetFocusedControlID();bool rail=id>=101&&id<=106;SetProperty("jf.rail",rail);
 for(int n=101;n<=106;n++){CGUIControl* c=const_cast<CGUIControl*>(GetControl(n));if(c)c->SetWidth(rail?224.0f:52.0f);}
 if(YT360::Keyboard::Key(id))keyboardFocus=id;
 if(YT360Native::PollLogin()){if(!subscriptionReturnPath.empty()){std::string target=subscriptionReturnPath;subscriptionReturnPath.clear();Browse(target,false);}else Home();return;}PollSearch();PollBranding();PollChannelSubscription();
 if((id<600||id>604)&&id!=610&&id!=611&&id!=612&&id!=650&&!(id>=620&&id<=623)&&id!=1510){m_backdropDue=0;m_focusPath.clear();SetProperty("jf.herochanging",false);return;}
 if((id>=600&&id<=604)||(id>=620&&id<=623))m_homeFocus=id;
 CFileItemList* list=id>=600&&id<=604?m_rows[id-600]:id>=620&&id<=623?m_rows[id-620]:m_browser;CGUIBaseContainer* c=(CGUIBaseContainer*)GetControl(id);int n=c?c->GetSelectedItem():-1;
 if(n>=0&&n<list->Size()){CFileItemPtr item=list->Get(n);if(item->GetPath().c_str()!=m_focusPath){m_focusPath=item->GetPath().c_str();SetProperty("jf.preview",item->GetLabel());m_pendingBackdrop=item->GetProperty("jf.backdrop").c_str();m_backdropDue=GetTickCount()+240;
  pendingHero=Detail();pendingHero.id=item->GetProperty("jf.id").c_str();pendingHero.path=item->GetPath().c_str();pendingHero.type=item->GetProperty("jf.type").c_str();pendingHero.title=item->GetLabel().c_str();if(pendingHero.type=="Episode"&&!item->GetProperty("jf.series").IsEmpty())pendingHero.title=item->GetProperty("jf.series").c_str();pendingHero.plot=item->GetProperty("jf.plot").c_str();pendingHero.meta=item->GetProperty("jf.meta").c_str();pendingHero.backdrop=m_pendingBackdrop;pendingHero.resume=item->GetPropertyDouble("jf.resume");if(m_mode=="home")SetProperty("jf.herochanging",true);
 }}
 if(m_backdropDue&&(LONG)(GetTickCount()-m_backdropDue)>=0){if(m_mode=="home"){SetHero(pendingHero);SetProperty("jf.herochanging",false);}else if(m_mode!="search")SetProperty("jf.backdrop",m_pendingBackdrop.c_str());m_backdropDue=0;}
}
void CGUIWindowHome::Library(bool remember){
 if(remember&&!m_path.empty()&&m_path!="jellyfin://library/")m_history.push_back(m_path);m_path="jellyfin://library/";Mode("library",105);YT360Native::RefreshAccount();
 TiXmlDocument doc;std::string error;if(!JF360::Request("/v1/library.xml",doc,error)){JF360::NoticeUI(error);return;}
 const char* ids[]={"history","playlists","liked","subscriptions"};int first=GetProperty("jf.googleconnected")=="true"?105:1760,total=0;std::string notice;
 for(int n=0;n<5;n++)m_rows[n]->Clear();
 for(int n=0;n<4;n++){
  const TiXmlElement* found=NULL;for(const TiXmlElement* section=doc.RootElement()?doc.RootElement()->FirstChildElement("section"):NULL;section;section=section->NextSiblingElement("section"))if(section->Attribute("id")&&std::string(section->Attribute("id"))==ids[n]){found=section;break;}
  if(found&&found->FirstChildElement("directory"))ParseList(found->FirstChildElement("directory"),m_rows[n]);
  SetProperty((std::string("jf.row")+char('0'+n)).c_str(),m_rows[n]->Size()>0);Bind(620+n,m_rows[n]);SetProperty((std::string("jf.librarynotice")+char('0'+n)).c_str(),T(found,"notice").c_str());
  if(m_rows[n]->Size()){total+=m_rows[n]->Size();if(first==1760||first==105)first=620+n;}
 }
 if(GetProperty("jf.googleconnected")!="true")notice="Sign in to view playlists, liked videos, and subscriptions.";else for(int n=0;n<4;n++){std::string value=GetProperty((std::string("jf.librarynotice")+char('0'+n)).c_str()).c_str();if(!value.empty()){notice=value;break;}}SetProperty("jf.librarynotice",notice.c_str());SetProperty("jf.libraryempty",total==0);m_homeFocus=first;Mode("library",first);
}
void CGUIWindowHome::Search(const std::string& page){
 if(searchJob)InterlockedExchange(&searchJob->cancel,1);
 if(page.find("jellyfin://channelsearch/")==0)searchKind="channels";else if(page.find("jellyfin://search/")==0)searchKind="videos";
 const std::string prefix=searchKind=="channels"?"jellyfin://channelsearch/":"jellyfin://search/";SetProperty("jf.searchkind",searchKind.c_str());
 if(page.compare(0,prefix.size(),prefix)==0){std::string value=page.substr(prefix.size());if(!value.empty()&&value[value.size()-1]=='/')value.resize(value.size()-1);searchText=YT360::Parameter("?q="+value,"q");}
 searchState.Change(GetTickCount(),0);searchFocusResults=false;keyboardFocus=1600;
 m_browser->Clear();Bind(1510,m_browser);m_path=prefix+JF360::Encode(searchText)+"/";
 SetProperty("jf.searchquery",searchText.empty()?"Search YouTube":searchText.c_str());SetProperty("jf.searcherror","");SetProperty("jf.searching",false);SetProperty("jf.searchempty",false);
 SetProperty("jf.searchstatus",searchText.empty()?"Type a title, channel, or topic":"Searching YouTube...");Mode("search",1600);
}
void CGUIWindowHome::SearchKind(const std::string& kind){searchKind=kind;Search();m_pendingFocus=kind=="channels"?1681:1680;}
void CGUIWindowHome::SearchKey(char key){
 if(key==8){if(searchText.empty())return;searchText.resize(searchText.size()-1);}
 else {if(searchText.size()>=100)return;searchText+=key;}
 if(searchJob)InterlockedExchange(&searchJob->cancel,1);
 searchState.Change(GetTickCount(),700);searchFocusResults=false;
 m_browser->Clear();Bind(1510,m_browser);SetProperty("jf.searchempty",false);
 m_path=(searchKind=="channels"?"jellyfin://channelsearch/":"jellyfin://search/")+JF360::Encode(searchText)+"/";SetProperty("jf.searchquery",searchText.empty()?"Search YouTube":searchText.c_str());
 SetProperty("jf.searcherror","");bool query=!YT360::TVSearch::Query(searchText).empty();SetProperty("jf.searching",query);SetProperty("jf.searchstatus",query?"Searching YouTube...":"Type a title, channel, or topic");
 if(GetFocusedControlID()==1510)m_pendingFocus=keyboardFocus;
}
void CGUIWindowHome::SubmitSearch(){
 // Start submits immediately. It does not invalidate a request already working on this query.
 searchFocusResults=true;
 if(!searchJob||searchJob->cancel||!searchState.Current(searchJob->revision)){searchState.Change(GetTickCount(),0);SetProperty("jf.searching",!YT360::TVSearch::Query(searchText).empty());SetProperty("jf.searcherror","");}
}
void CGUIWindowHome::PollSearch(){
 std::string query=YT360::TVSearch::Query(searchText);
 if(searchJob&&searchThread&&WaitForSingleObject(searchThread,0)==WAIT_OBJECT_0){
  bool current=m_mode=="search"&&searchState.Current(searchJob->revision)&&!searchJob->cancel;
  if(current){
   bool parsed=false;
   if(searchJob->ok){TiXmlDocument d;d.Parse(searchJob->response.c_str());parsed=!d.Error()&&d.RootElement()&&ParseList(d.RootElement(),m_browser);}
   if(parsed){Bind(1510,m_browser);SetProperty("jf.searchempty",m_browser->Size()==0);SetProperty("jf.searcherror","");SetProperty("jf.searchstatus",m_browser->Size()?"":"No videos found. Try a different search.");if(searchFocusResults&&m_browser->Size())m_pendingFocus=1510;}
   else{SetProperty("jf.searcherror",(searchJob->failure.empty()?"Search failed. Press Start to retry.":searchJob->failure.substr(0,180)).c_str());SetProperty("jf.searchstatus","");}
   searchState.Finish(searchJob->revision);SetProperty("jf.searching",false);searchFocusResults=false;
  }
  CloseHandle(searchThread);searchThread=NULL;delete searchJob;searchJob=NULL;
 }
 if(m_mode!="search")return;
 if(searchJob&&searchState.Current(searchJob->revision)&&GetTickCount()-searchStartedAt>4000)SetProperty("jf.searchstatus","Still searching. You can keep typing.");
 if(searchJob||!searchState.Ready(GetTickCount()))return;
 if(query.empty()){searchState.Finish(searchState.Revision());SetProperty("jf.searching",false);SetProperty("jf.searchstatus","Type a title, channel, or topic");return;}
 JF360::Config config;if(!JF360::Connection(config))return;
 searchJob=new FetchJob();searchJob->timeout=12;searchJob->revision=searchState.Revision();searchJob->url=JF360::ListingUrl(config,(searchKind=="channels"?"jellyfin://channelsearch/":"jellyfin://search/")+JF360::Encode(query)+"/");
 searchStartedAt=GetTickCount();SetProperty("jf.searchstatus","Searching YouTube...");SetProperty("jf.searching",true);searchThread=CreateThread(NULL,0,Fetch,searchJob,0,NULL);
 if(!searchThread){searchState.Finish(searchJob->revision);delete searchJob;searchJob=NULL;SetProperty("jf.searching",false);SetProperty("jf.searchstatus","");SetProperty("jf.searcherror","Could not start search. Press Start to retry.");}
}
void CGUIWindowHome::Render(){CGUIWindow::Render();if(m_pendingFocus){int focus=m_pendingFocus;m_pendingFocus=0;SET_CONTROL_FOCUS(focus,0);}}
