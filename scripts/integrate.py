#!/usr/bin/env python3
"""Apply the standalone client to the recovered native player source."""
from pathlib import Path
import shutil, xml.etree.ElementTree as E
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'native-source'
def replace(path,before,after):
 p=SRC/path;s=p.read_text(encoding='utf-8-sig')
 if s.count(before)!=1:raise RuntimeError('Missing or ambiguous anchor in '+str(path)+': '+before[:70])
 p.write_text(s.replace(before,after),encoding='utf-8')
module=SRC/'xbmc360/youtube360';module.mkdir(exist_ok=True)
for name in ('YouTubeClient.h','YouTubeClient.cpp','YouTubeNative.h','YouTubeNative.cpp'):
 shutil.copy2(ROOT/'src'/name,module/name)
shutil.copy2(ROOT/'vendor/picojson.h',module/'picojson.h')
project=SRC/'xbmc360/xbmc360.vcxproj';ns='http://schemas.microsoft.com/developer/msbuild/2003';E.register_namespace('',ns)
tree=E.parse(project);group=E.SubElement(tree.getroot(),'{'+ns+'}ItemGroup')
for name in ('YouTubeClient.cpp','YouTubeNative.cpp'):E.SubElement(group,'{'+ns+'}ClCompile',Include='youtube360\\'+name)
tree.write(project,encoding='utf-8',xml_declaration=True)
home=Path('xbmc360/guilib/windows/GUIWindowHome.cpp')
replace(home,'#include "GUIWindowHome.h"','#include "GUIWindowHome.h"\n#include "youtube360/YouTubeNative.h"\n#include "youtube360/YouTubeClient.h"')
replace(home,'FetchJob* searchJob=NULL;', 'FetchJob* searchJob=NULL;')
replace(home,' FetchJob* j=(FetchJob*)context;DWORD started=GetTickCount();',' FetchJob* j=(FetchJob*)context;DWORD started=GetTickCount();\n if(YT360Native::Address(j->url)){j->ok=YT360Native::Dispatch(j->url,j->response,j->failure,&j->cancel);j->status=j->ok?200:0;j->result=j->ok?CURLE_OK:CURLE_RECV_ERROR;j->elapsed=GetTickCount()-started;InterlockedExchange(&j->done,1);return 0;}')
replace(home,'if(stream.compare(0,config.bridge.size()+11,config.bridge+"/v1/stream/")!=0)', 'if(!YT360::MediaURL(stream))')
replace(home,'playBase=q=="original"?0:seconds;', 'playBase=0;playQuality="original";')
replace(home,'if(q=="original")file.m_lStartOffset=(long)(seconds*75);', 'file.SetMimeType("video/mp4");file.m_lStartOffset=(long)(seconds*75);')
replace(home,'m_homeFocus(1201)', 'm_homeFocus(602)')
replace(home,'prefs.Load();JF360::CaptureLog(2,', 'YT360Native::Initialize();prefs.Load();JF360::CaptureLog(2,')
s=(SRC/home).read_text()
start=s.index('void CGUIWindowHome::Connect(){');end=s.index('void CGUIWindowHome::PollBranding()',start)
s=s[:start]+'''void CGUIWindowHome::Connect(){
 SetProperty("jf.server","YouTube360");SetProperty("jf.savedlabel","Browse YouTube");SetProperty("jf.saved",true);
 SetProperty("jf.signinlabel","Sign in with Google");SetProperty("jf.bridge","Standalone client. No server or bridge required.");SetProperty("jf.backdrop","");Mode("connect",1001);
}
'''+s[end:]
s=s.replace('Mode("home",first==104||showcase.empty()?first:m_homeFocus>=600&&m_homeFocus<=604?first:1201);','Mode("home",first);')
s=s.replace('PollSearch();PollBranding();','if(YT360Native::PollLogin()){Home();return;}PollSearch();PollBranding();')
s=s.replace('if(id==1416){std::vector<std::string> names;', 'if(id==1417){YT360Native::SponsorSettings();return true;}if(id==1418){YT360Native::SignOut();Connect();return true;}if(id==1323){Browse("jellyfin://suggestions/"+detail.id+"/");return true;}if(id==1416){std::vector<std::string> names;')
s=s.replace('if(id==1405){g_windowManager.ActivateWindow(WINDOW_SETTINGS_MENU);return true;}','if(id==1405){YT360Native::ConfigureGoogle();return true;}')
s=s.replace('if(id==1002){JF360::Setup();JF360::Config c;if(JF360::Connection(c))StartHome();return true;}','if(id==1002){JF360::Setup();return true;}')
s=s.replace('void UpdateTimedText(){UpdateSeekFeedback();Prop("jf.caption",active?JF360::CaptionAt(captions,Position()):"");}', '''void UpdateTimedText(){
 UpdateSeekFeedback();Prop("jf.caption",active?JF360::CaptionAt(captions,Position()):"");
 static std::string skippedVideo;static double lastSkip=-1;
 if(active&&!busy&&!changing&&g_application.m_pPlayer&&g_application.m_pPlayer->CanSeek()){
  if(skippedVideo!=playing.id){skippedVideo=playing.id;lastSkip=-1;}
  double target=YT360Native::SponsorTarget(Position(),lastSkip);
  if(target>=0){lastSkip=target;g_application.SeekTime(target);JF360::CaptureLog(2,"SponsorBlock requested a segment skip");}
 }
}''')
s=s.replace('quality("480p"),accent("ff00b4e8")','quality("original"),accent("ffff0033")')
s=s.replace('if(accent.size()!=8||accent.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)accent="ff00b4e8";', 'if(accent.size()!=8||accent.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)accent="ffff0033";')
s=s.replace('loadingStatus(false),debugOverlay(false),introEnabled(true)', 'loadingStatus(false),debugOverlay(false),introEnabled(false)')
s=s.replace('Jellyfin blue','YouTube red').replace('ff00b4e8','ffff0033')
s=s.replace('Search movies and series','Search YouTube').replace('Search could not reach the bridge.','Search request failed.')
s=s.replace('Bridge connection: ','YouTube request: ').replace('Bridge returned an invalid playback address.','YouTube returned an unsupported media address.')
s=s.replace('Connect to a bridge first.','Initialize the standalone client first.').replace('Loading your library','Loading YouTube').replace('Loading movie','Loading video')
(SRC/home).write_text(s)
protocol=Path('xbmc360/jellyfin360/Protocol.cpp')
replace(protocol,'#include "Protocol.h"','#include "Protocol.h"\n#include "youtube360/YouTubeClient.h"')
replace(protocol,'!Starts(i.thumb,config.bridge+"/v1/image/")','!YT360::ImageURL(i.thumb)')
replace(protocol,'!Starts(i.backdrop,config.bridge+"/v1/image/")','!YT360::ImageURL(i.backdrop)')
replace(protocol,'const char* keys[]={"key=","api_key=","access_token=","token=","pairing=","password=","pw="};', 'const char* keys[]={"key=","api_key=","access_token=","token=","pairing=","password=","pw=","client_secret=","refresh_token=","device_code=","sig=","signature="};')
replace(protocol,'for(int k=0;k<7;k++)','for(int k=0;k<12;k++)')
curl=Path('xbmc360/filesystem/CurlFile.cpp')
replace(curl,'curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 0L);','curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);\n    curl_easy_setopt(h, CURLOPT_CAINFO, "D:\\\\youtube360-cacert.pem");')
replace(curl,'curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 0L);','curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);')
for p in (SRC/'xbmc360').rglob('*'):
 if p.suffix.lower() not in ('.cpp','.h','.xml'):continue
 try:s=p.read_text(encoding='utf-8-sig')
 except UnicodeError:continue
 n=s.replace('jellyfin360-settings.xml','youtube360-settings.xml').replace('jellyfin360-debug.log','youtube360-debug.log').replace('jellyfin360.previous.log','youtube360.previous.log').replace('jellyfin360.log','youtube360.log').replace('Jellyfin360 0.11.0','YouTube360 0.1.0 experimental')
 if n!=s:p.write_text(n,encoding='utf-8')
# This source marker is retained for the existing compiler driver.
(SRC/'YOUTUBE360-STATUS.txt').write_text('Experimental standalone client; source compilation and console testing are separate checks.\nNo YouTube login or video playback has been verified on Xbox hardware.\n')
print('Standalone source integration prepared')
