// YouTube360 native client. GPL-2.0-or-later.
#include "YouTubeClient.h"
#include "Sabr.h"
#include <algorithm>
#include <sstream>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <memory>
namespace YT360 {
typedef picojson::value V; typedef picojson::object O; typedef picojson::array A;
static const V empty;
static const V& Get(const V& v,const std::string& k){if(!v.is<O>())return empty;O::const_iterator i=v.get<O>().find(k);return i==v.get<O>().end()?empty:i->second;}
static std::string S(const V& v){return v.is<std::string>()?v.get<std::string>():"";}
static std::string S(const V& v,const std::string& k){return S(Get(v,k));}
static double N(const V& v){if(v.is<double>())return v.get<double>();if(v.is<std::string>())return std::atof(v.get<std::string>().c_str());return 0;}
static double N(const V& v,const std::string& k){return N(Get(v,k));}
static std::string Num(double n){std::ostringstream s;s.precision(15);s<<n;return s.str();}
static bool Flag(const V& v,const char* k,bool d){const V& p=Get(v,k);return p.is<bool>()?p.get<bool>():d;}
static std::string Text(const V& v){if(v.is<std::string>())return S(v);std::string x=S(v,"simpleText");const V& runs=Get(v,"runs");if(runs.is<A>())for(size_t i=0;i<runs.get<A>().size();i++)x+=S(runs.get<A>()[i],"text");return x;}
static std::string Tag(const char* k,const std::string& v){return std::string("<")+k+">"+Escape(v)+"</"+k+">";}
std::string Escape(const std::string& v){std::string s;for(size_t i=0;i<v.size();i++){unsigned char c=v[i];switch(c){case '&':s+="&amp;";break;case '<':s+="&lt;";break;case '>':s+="&gt;";break;case '"':s+="&quot;";break;case '\'':s+="&apos;";break;default:if(c>=32||c=='\n'||c=='\r'||c=='\t')s+=(char)c;}}return s;}
std::string Encode(const std::string& v){const char* h="0123456789ABCDEF";std::string s;for(size_t i=0;i<v.size();i++){unsigned char c=v[i];if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')s+=(char)c;else{s+='%';s+=h[c>>4];s+=h[c&15];}}return s;}
static int Hex(char c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;if(c>='a'&&c<='f')return c-'a'+10;return -1;}
static std::string Decode(const std::string& s){std::string r;for(size_t i=0;i<s.size();i++){if(s[i]=='%'&&i+2<s.size()&&Hex(s[i+1])>=0&&Hex(s[i+2])>=0){char c=(char)(Hex(s[i+1])*16+Hex(s[i+2]));if(!c)return "";r+=c;i+=2;}else r+=s[i]=='+'?' ':s[i];}return r;}
std::string Parameter(const std::string& s,const std::string& key){size_t n=s.find('?');if(n==std::string::npos)return "";n++;while(n<s.size()){size_t e=s.find('&',n);if(e==std::string::npos)e=s.size();size_t q=s.find('=',n);if(q<e&&Decode(s.substr(n,q-n))==key)return Decode(s.substr(q+1,e-q-1));n=e+1;}return "";}
static std::string Host(const std::string& u){if(u.compare(0,8,"https://")||u.size()>16384||u.find_first_of("\r\n\t \\")!=std::string::npos)return "";size_t e=u.find_first_of("/?#",8);std::string h=u.substr(8,e==std::string::npos?e:e-8);if(h.find('@')!=std::string::npos||h.find('%')!=std::string::npos||h.find(':')!=std::string::npos)return "";for(size_t i=0;i<h.size();i++)h[i]=(char)std::tolower((unsigned char)h[i]);return h;}
static bool Domain(const std::string& h,const std::string& d){return h==d||(h.size()>d.size()+1&&h.compare(h.size()-d.size(),d.size(),d)==0&&h[h.size()-d.size()-1]=='.');}
bool MediaURL(const std::string& u){return Domain(Host(u),"googlevideo.com");}
bool ImageURL(const std::string& u){const std::string h=Host(u);return Domain(h,"ytimg.com")||Domain(h,"ggpht.com")||Domain(h,"googleusercontent.com");}
bool VideoID(const std::string& s){return s.size()==11&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
bool ParseJSON(const std::string& s,V& v,std::string& e){e.clear();v=V();if(s.empty()||s.size()>4*1024*1024){e="The server response is empty or too large.";return false;}bool quoted=false,escaped=false;unsigned depth=0,nodes=0;for(size_t i=0;i<s.size();i++){char c=s[i];if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;}else if(c=='"')quoted=true;else if(c=='{'||c=='['){if(++depth>64){e="JSON nesting exceeds the console limit.";return false;}nodes++;}else if(c=='}'||c==']'){if(depth)depth--;}else if(c==','||c==':')nodes++;if(nodes>100000){e="JSON response has too many elements.";return false;}}std::string why=picojson::parse(v,s);if(!why.empty()){e="The server returned invalid JSON.";return false;}return true;}
bool SelectStream(const V& p,std::string& url,std::string& error,int maxHeight){
 url.clear();error.clear();
 const V& play=Get(p,"playabilityStatus");std::string status=S(play,"status");
 if(status!="OK"){error=S(play,"reason");if(error.empty())error="YouTube did not authorize playback ("+status+").";return false;}
 const V& fs=Get(Get(p,"streamingData"),"formats");int best=-1;
 if(fs.is<A>())for(size_t i=0;i<fs.get<A>().size();i++){
  const V& f=fs.get<A>()[i];std::string mime=S(f,"mimeType"),u=S(f,"url");double height=N(f,"height");
  if(!S(f,"drmTrackType").empty()||Get(f,"drmFamilies").is<A>()||mime.find("video/mp4")!=0||mime.find("avc1")==std::string::npos||mime.find("mp4a")==std::string::npos||height>std::min(1080,maxHeight)||height<1||N(f,"fps")>30||N(f,"width")>1920||!MediaURL(u))continue;
  if((int)height>best){url=u;best=(int)height;}
 }
 if(best>=0)return true;
 error="No directly playable H.264/AAC MP4 was offered. A compatible AVC/AAC stream URL is required; protected or unavailable formats cannot be opened.";return false;
}

bool SelectPlayback(const V& p,StreamChoice& choice,std::string& error,int maxHeight,bool combinedOnly){
 choice=StreamChoice();std::string progressive;
 bool muxed=SelectStream(p,progressive,error,maxHeight);
 if(S(Get(p,"playabilityStatus"),"status")!="OK")return false;
 const V& data=Get(p,"streamingData");const V& formats=Get(data,"formats");
 if(muxed){
  choice.video=progressive;
  if(formats.is<A>())for(size_t i=0;i<formats.get<A>().size();i++)if(S(formats.get<A>()[i],"url")==progressive){choice.height=(int)N(formats.get<A>()[i],"height");choice.fps=(int)N(formats.get<A>()[i],"fps");}
 }
 if(combinedOnly)return muxed;

 const V& adaptive=Get(data,"adaptiveFormats");std::string audio;double audioRate=-1;
 if(adaptive.is<A>())for(size_t i=0;i<adaptive.get<A>().size();i++){
  const V& f=adaptive.get<A>()[i];std::string mime=S(f,"mimeType"),u=S(f,"url");
  double rate=N(f,"bitrate");
  if(!S(f,"drmTrackType").empty()||Get(f,"drmFamilies").is<A>()||!MediaURL(u))continue;
  if(mime.find("audio/mp4")!=0||mime.find("mp4a.40.2")==std::string::npos||N(f,"audioChannels")>2||rate>160000||rate<1)continue;
  if(Get(f,"audioTrack").is<O>()&&!Flag(Get(f,"audioTrack"),"audioIsDefault",true))continue;
  if(rate>audioRate){audio=u;audioRate=rate;}
 }
 double selectedRate=0;
 if(!audio.empty()&&adaptive.is<A>())for(size_t i=0;i<adaptive.get<A>().size();i++){
  const V& f=adaptive.get<A>()[i];std::string mime=S(f,"mimeType"),u=S(f,"url");
  int height=(int)N(f,"height");double rate=N(f,"bitrate");
  if(!S(f,"drmTrackType").empty()||Get(f,"drmFamilies").is<A>()||!MediaURL(u))continue;
  if(mime.find("video/mp4")!=0||mime.find("avc1")==std::string::npos||mime.find("mp4a")!=std::string::npos||height<1||height>std::min(1080,maxHeight)||N(f,"fps")>30||N(f,"width")>1920||rate>12000000)continue;
  if(height>choice.height||(height==choice.height&&!choice.audio.empty()&&rate>selectedRate)){
   choice.video=u;choice.audio=audio;choice.height=height;choice.fps=(int)N(f,"fps");selectedRate=rate;
  }
 }
 if(choice.video.empty())return false;
 error.clear();return true;
}

bool CheckMediaReply(const Reply& r,std::string& error){
 error.clear();
 if(!r.error.empty()){error=r.error;return false;}
 if(r.status!=200&&r.status!=206){
  error="The video server returned HTTP "+Num(r.status)+". This stream cannot be opened.";
  return false;
 }
 // HTML error pages can arrive with a successful HTTP status. Require an MP4 header.
 if(r.contentType.find("text/")==0||r.contentType.find("json")!=std::string::npos||r.body.size()<12||r.body.compare(4,4,"ftyp")!=0){
  error="The video server returned an error page or an unsupported media response instead of an MP4.";
  return false;
 }
 return true;
}
std::string RedactMediaURLs(const std::string& text){
 std::string out=text;size_t pos=0;
 while((pos=out.find("https://",pos))!=std::string::npos){
  size_t end=out.find_first_of(" \r\n\t\"'<>|",pos);if(end==std::string::npos)end=out.size();
  std::string u=out.substr(pos,end-pos);size_t query=u.find('?');
  if(query!=std::string::npos&&MediaURL(u)){
   out.replace(pos+query,end-pos-query,"?[redacted-media-query]");
   pos+=query+23;
  }else pos=end;
 }
 return out;
}
std::vector<Segment> ParseSegments(const V& v,bool sponsors,bool intros,bool outros,double duration){std::vector<Segment> r;if(!v.is<A>())return r;for(size_t i=0;i<v.get<A>().size()&&r.size()<256;i++){const V& x=v.get<A>()[i];std::string cat=S(x,"category"),action=S(x,"actionType");if(!(sponsors&&cat=="sponsor")&&!(intros&&cat=="intro")&&!(outros&&cat=="outro"))continue;if(!action.empty()&&action!="skip")continue;const V& t=Get(x,"segment");if(!t.is<A>()||t.get<A>().size()!=2||!t.get<A>()[0].is<double>()||!t.get<A>()[1].is<double>())continue;Segment a;a.start=N(t.get<A>()[0]);a.end=N(t.get<A>()[1]);a.category=cat;if(!(a.start>=0&&a.end>a.start&&a.end<=604800))continue;if(duration>0){if(a.start>=duration)continue;if(a.end>duration)a.end=duration;}r.push_back(a);}return r;}
double SkipTarget(const std::vector<Segment>& segments,double position,double last){double target=position;for(size_t pass=0;pass<segments.size()+1;pass++){double prev=target;for(size_t i=0;i<segments.size();i++)if(target>=segments[i].start&&target<segments[i].end)target=std::max(target,segments[i].end);if(prev==target)break;}return target>position&&std::fabs(target-last)>0.25?target:-1;}

double SkipState::Update(const std::vector<Segment>& segments,double position){
 if(!(position>=0&&position<=604800)){Reset();return -1;}
 // Re-arm after a completed seek, or a deliberate backward seek. A failed seek
 // remains suppressed so that the player is not asked to seek every frame.
 if(m_target>=0&&(position>=m_target||(m_position>=0&&position<m_position-0.5)))m_target=-1;
 m_position=position;
 double target=SkipTarget(segments,position,m_target);
 if(target>=0)m_target=target;
 return target;
}
Client::Client(Transport& h,Store& s,const Clock* clock,PlayerScript* script):m_sabrReady(0),m_sabrSerial(0),m_http(h),m_store(s),m_clock(clock),m_script(script),m_scriptAt(0),m_signatureTimestamp(0),m_dislikeRetryAt(0),m_playerAt(0),m_lastStatus(0),m_expiry(0),m_deviceExpiry(0),m_pollAt(0),m_interval(5),m_sponsors(true),m_intros(false),m_outros(false){
 V v;std::string e;if(ParseJSON(s.Read("google"),v,e)){
  const V& config=Get(v,"installed").is<O>()?Get(v,"installed"):v;
  m_client=S(config,"client_id");m_secret=S(config,"client_secret");
 }
 if(ParseJSON(s.Read("account"),v,e)&&!m_client.empty()&&(S(v,"client_id").empty()||S(v,"client_id")==m_client)){m_access=S(v,"access_token");m_refresh=S(v,"refresh_token");m_expiry=N(v,"expires_at");m_name=S(v,"name");m_scope=S(v,"scope");}
 if(ParseJSON(s.Read("preferences"),v,e)){m_sponsors=Flag(v,"sponsor",true);m_intros=Flag(v,"intro",false);m_outros=Flag(v,"outro",false);}
 if(ParseJSON(s.Read("history"),v,e)&&v.is<A>())for(size_t i=0;i<v.get<A>().size()&&i<100;i++){const V& q=v.get<A>()[i];Video a;a.id=S(q,"id");a.title=S(q,"title");a.channel=S(q,"channel");a.channelId=S(q,"channelId");a.thumb=S(q,"thumb");a.duration=N(q,"duration");a.resume=N(q,"resume");if(VideoID(a.id)){m_videos[a.id]=a;m_history.push_back(a.id);}}
}

Client::~Client(){delete m_sabrReady;}
bool Client::ImportGoogleConfig(const std::string& input,std::string& error){
 V parsed;if(!ParseJSON(input,parsed,error)){error="Choose the Google-issued TV OAuth JSON file.";return false;}
 const V& config=Get(parsed,"installed").is<O>()?Get(parsed,"installed"):parsed;
 std::string id=S(config,"client_id"),secret=S(config,"client_secret");
 if(id.empty()||id.size()>512||secret.size()>512||id.find_first_of("\r\n\t ")!=std::string::npos||secret.find_first_of("\r\n")!=std::string::npos){error="The Google setup file has no valid OAuth client ID.";return false;}
 if(Get(parsed,"web").is<O>()){error="Create a TVs and Limited Input devices OAuth client, then import its JSON.";return false;}
 O canonical;canonical["client_id"]=V(id);canonical["client_secret"]=V(secret);
 if(!m_store.Write("google",V(canonical).serialize())){error="Could not save Google setup. Check that the app folder is writable.";return false;}
 bool changed=id!=m_client||secret!=m_secret;m_client=id;m_secret=secret;
 if(changed){ClearLogin();if(!SaveAccount()){error="Google setup changed, but the old account file could not be cleared. Sign in again after checking the app folder.";return false;}}
 error.clear();return true;
}
double Client::Now() const{return m_clock?m_clock->Now():(double)std::time(NULL);}
void Client::ClearLogin(){
 m_access.clear();m_refresh.clear();m_name.clear();m_scope.clear();m_deviceScope.clear();m_votesCache.clear();m_expiry=0;
 m_device.clear();m_userCode.clear();m_verify.clear();m_deviceExpiry=0;m_pollAt=0;m_interval=5;
}
bool Client::SaveAccount(){
 O a;a["client_id"]=V(m_client);a["access_token"]=V(m_access);a["refresh_token"]=V(m_refresh);a["expires_at"]=V(m_expiry);a["name"]=V(m_name);a["scope"]=V(m_scope);
 return m_store.Write("account",V(a).serialize());
}
bool Client::SavePreferences(){
 O f;f["sponsor"]=V(m_sponsors);f["intro"]=V(m_intros);f["outro"]=V(m_outros);
 return m_store.Write("preferences",V(f).serialize());
}
bool Client::SaveHistory(){
 A rows;for(size_t i=0;i<m_history.size()&&i<100;i++){
  const Video& v=m_videos[m_history[i]];O x;x["id"]=V(v.id);x["title"]=V(v.title);x["channel"]=V(v.channel);x["channelId"]=V(v.channelId);x["thumb"]=V(v.thumb);x["duration"]=V(v.duration);x["resume"]=V(v.resume);rows.push_back(V(x));
 }
 return m_store.Write("history",V(rows).serialize());
}
bool Client::JSONRequest(const std::string& method,const std::string& url,const std::string& body,bool auth,V& out,std::string& e,const std::string& type,const std::vector<std::string>& extra){
 e.clear();out=V();m_lastStatus=0;
 std::vector<std::string> heads=extra;heads.push_back("Content-Type: "+type);heads.push_back("Accept: application/json");
 if(auth){if(!Refresh(e))return false;heads.push_back("Authorization: Bearer "+m_access);}
 Reply r=m_http.Send(method,url,body,heads);m_lastStatus=r.status;
 // A cached token can be revoked before its advertised expiry. Retry once.
 if(auth&&r.error.empty()&&r.status==401&&!m_refresh.empty()){
  m_expiry=0;if(!Refresh(e))return false;
  heads.back()="Authorization: Bearer "+m_access;
  r=m_http.Send(method,url,body,heads);m_lastStatus=r.status;
 }
 if(!r.error.empty()){m_lastStatus=0;e=r.error;return false;}
 if(r.status==204&&r.body.empty()){out=V(O());return true;}
 if(!ParseJSON(r.body,out,e))return false;
 if(r.status<200||r.status>=300){
  std::string why=S(out,"error_description");if(why.empty())why=S(Get(out,"error"),"message");if(why.empty())why=S(out,"error");
  e="HTTP "+Num(r.status)+": "+why.substr(0,240);return false;
 }
 return true;
}
bool Client::Refresh(std::string& e){
 if(!m_access.empty()&&m_expiry>Now()+90)return true;
 if(m_refresh.empty()){e="Sign in to access your account.";return false;}
 V v;std::string body="client_id="+Encode(m_client)+"&refresh_token="+Encode(m_refresh)+"&grant_type=refresh_token";
 if(!m_secret.empty())body+="&client_secret="+Encode(m_secret);
 if(!JSONRequest("POST","https://oauth2.googleapis.com/token",body,false,v,e,"application/x-www-form-urlencoded")){
  if(S(v,"error")=="invalid_grant"){
   ClearLogin();bool saved=SaveAccount();e="Google access expired or was revoked. Sign in again.";
   if(!saved)e+=" The saved account could not be removed from this drive.";
  }
  return false;
 }
 std::string token=S(v,"access_token");double life=N(v,"expires_in");
 if(token.empty()||token.size()>8192||token.find_first_of("\r\n")!=std::string::npos||life<=0){e="Google returned an incomplete access token.";return false;}
 m_access=token;m_expiry=Now()+life;if(!S(v,"scope").empty())m_scope=S(v,"scope");if(!S(v,"refresh_token").empty())m_refresh=S(v,"refresh_token");
 if(!SaveAccount()){e="Could not save the refreshed account on this drive.";return false;}return true;
}
bool Client::API(const std::string& route,V& out,std::string& e){return JSONRequest("GET","https://www.googleapis.com/youtube/v3/"+route,"",true,out,e);}
static std::string ImageCandidate(const std::string& input){std::string u=input;if(u.compare(0,2,"//")==0)u="https:"+u;return ImageURL(u)?u:"";}
static std::string Thumbnail(const V& v){
 const V& nested=Get(Get(v,"thumbnail"),"thumbnails");const V& direct=Get(v,"thumbnails");const V& array=nested.is<A>()?nested:direct;
 if(array.is<A>())for(size_t i=array.get<A>().size();i>0;i--){std::string u=ImageCandidate(S(array.get<A>()[i-1],"url"));if(!u.empty())return u;}
 const char* keys[]={"maxres","high","medium","default"};for(int n=0;n<4;n++){std::string u=ImageCandidate(S(Get(direct,keys[n]),"url"));if(!u.empty())return u;}return "";
}
void Client::Remember(const Video& v){if(!VideoID(v.id))return;std::map<std::string,Video>::iterator i=m_videos.find(v.id);double resume=i==m_videos.end()?0:i->second.resume;if(i==m_videos.end()&&m_videos.size()>=512){for(std::map<std::string,Video>::iterator old=m_videos.begin();old!=m_videos.end();++old)if(std::find(m_history.begin(),m_history.end(),old->first)==m_history.end()){m_videos.erase(old);break;}}Video a=v;if(a.thumb.empty())a.thumb="https://i.ytimg.com/vi/"+a.id+"/hqdefault.jpg";a.resume=resume;m_videos[a.id]=a;}

static double DurationText(const std::string& text){
 if(text.empty()||text.size()>12||text.find_first_not_of("0123456789:")!=std::string::npos||text.find(':')==std::string::npos)return 0;
 double seconds=0;size_t start=0;
 while(start<text.size()){size_t end=text.find(':',start);if(end==std::string::npos)end=text.size();seconds=seconds*60+std::atoi(text.substr(start,end-start).c_str());start=end+1;}
 return seconds<=604800?seconds:0;
}
void Client::Collect(const V& v,std::vector<Video>& out,unsigned depth){
 if(depth>36||out.size()>=48)return;
 if(v.is<O>()){
  const char* ads[]={"adSlotRenderer","inFeedAdLayoutRenderer","promotedSparklesWebRenderer","promotedVideoRenderer"};
  for(int i=0;i<4;i++)if(Get(v,ads[i]).is<O>())return;
  Video video;bool found=false;
  const char* renderers[]={"videoRenderer","compactVideoRenderer","gridVideoRenderer"};
  for(int i=0;i<3;i++){
   const V& q=Get(v,renderers[i]);if(!q.is<O>())continue;found=true;
   video.id=S(q,"videoId");video.title=Text(Get(q,"title"));video.channel=Text(Get(q,"ownerText"));
   if(video.channel.empty())video.channel=Text(Get(q,"shortBylineText"));
   video.description=Text(Get(q,"descriptionSnippet"));video.thumb=Thumbnail(q);video.duration=DurationText(Text(Get(q,"lengthText")));break;
  }
  const V& lockup=Get(v,"lockupViewModel");
  if(lockup.is<O>()){
   found=true;if(S(lockup,"contentType")!="LOCKUP_CONTENT_TYPE_VIDEO")return;
   video.id=S(lockup,"contentId");const V& meta=Get(Get(lockup,"metadata"),"lockupMetadataViewModel");
   video.title=S(Get(meta,"title"),"content");
   const V& rows=Get(Get(Get(meta,"metadata"),"contentMetadataViewModel"),"metadataRows");
   if(rows.is<A>()&&!rows.get<A>().empty()){
    const V& parts=Get(rows.get<A>()[0],"metadataParts");
    if(parts.is<A>()&&!parts.get<A>().empty())video.channel=S(Get(parts.get<A>()[0],"text"),"content");
   }
   const V& image=Get(Get(lockup,"contentImage"),"thumbnailViewModel");
   const V& sources=Get(Get(image,"image"),"sources");
   if(sources.is<A>())for(size_t i=sources.get<A>().size();i>0;i--){std::string url=S(sources.get<A>()[i-1],"url");if(ImageURL(url)){video.thumb=url;break;}}
   const V& overlays=Get(image,"overlays");
   if(overlays.is<A>())for(size_t i=0;i<overlays.get<A>().size();i++){
    const V& badges=Get(Get(overlays.get<A>()[i],"thumbnailBottomOverlayViewModel"),"badges");
    if(badges.is<A>())for(size_t j=0;j<badges.get<A>().size();j++){
     double time=DurationText(S(Get(badges.get<A>()[j],"thumbnailBadgeViewModel"),"text"));if(time>0)video.duration=time;
    }
   }
  }
  if(found){
   if(!VideoID(video.id)||video.title.empty())return;
   for(size_t i=0;i<out.size();i++)if(out[i].id==video.id)return;
   Remember(video);out.push_back(m_videos[video.id]);return;
  }
  for(O::const_iterator i=v.get<O>().begin();i!=v.get<O>().end();i++)Collect(i->second,out,depth+1);
 }else if(v.is<A>())for(size_t i=0;i<v.get<A>().size();i++)Collect(v.get<A>()[i],out,depth+1);
}
static bool InitialJSON(const std::string& html,V& v,std::string& e){size_t n=html.find("ytInitialData");if(n==std::string::npos){e="YouTube did not return browsing data.";return false;}n=html.find('{',n);if(n==std::string::npos)return false;bool quote=false,slash=false;unsigned depth=0;for(size_t i=n;i<html.size();i++){char c=html[i];if(quote){if(slash)slash=false;else if(c=='\\')slash=true;else if(c=='"')quote=false;}else if(c=='"')quote=true;else if(c=='{')depth++;else if(c=='}'&&depth&&!--depth)return ParseJSON(html.substr(n,i-n+1),v,e);}e="YouTube browsing data was incomplete.";return false;}
bool Client::Search(const std::string& query,std::vector<Video>& out,std::string& e){
 if(SignedIn()){V v;if(!API("search?part=snippet&type=video&maxResults=24&q="+Encode(query),v,e))return false;const V& rows=Get(v,"items");if(rows.is<A>())for(size_t i=0;i<rows.get<A>().size();i++){const V& q=rows.get<A>()[i];const V& s=Get(q,"snippet");Video a;a.id=S(Get(q,"id"),"videoId");a.title=S(s,"title");a.channel=S(s,"channelTitle");a.channelId=S(s,"channelId");a.description=S(s,"description");a.thumb=Thumbnail(s);if(VideoID(a.id)){Remember(a);out.push_back(m_videos[a.id]);}}return true;}
 std::vector<std::string> headers;Reply r=m_http.Send("GET","https://www.youtube.com/results?search_query="+Encode(query),"",headers);if(!r.error.empty()){e=r.error;return false;}if(r.status!=200){e="YouTube browsing returned HTTP "+Num(r.status);return false;}V v;if(!InitialJSON(r.body,v,e))return false;Collect(v,out,0);return true;
}

bool Client::Suggest(const std::string& id,std::vector<Video>& out,std::string& e){
 if(!VideoID(id)){e="Invalid video ID.";return false;}
 std::vector<std::string> headers;headers.push_back("User-Agent: Mozilla/5.0");
 Reply page=m_http.Send("GET","https://www.youtube.com/watch?v="+Encode(id)+"&hl=en","",headers);V data;
 if(page.error.empty()&&page.status==200&&InitialJSON(page.body,data,e)){
  const V& related=Get(Get(Get(data,"contents"),"twoColumnWatchNextResults"),"secondaryResults");
  Collect(related.is<O>()?related:data,out,0);
  for(size_t i=0;i<out.size();)if(out[i].id==id)out.erase(out.begin()+i);else i++;
  if(!out.empty()){m_http.Trace("Suggestions: guest watch-page recommendations");e.clear();return true;}
 }
 m_http.Trace("Suggestions: channel search fallback");
 std::map<std::string,Video>::const_iterator known=m_videos.find(id);
 std::string query=id;if(known!=m_videos.end())query=known->second.channel.empty()?known->second.title:known->second.channel;
 return Search(query,out,e);
}
bool Client::Popular(std::vector<Video>& out,std::string& e){if(!SignedIn())return Search("popular videos",out,e);V v;if(!API("videos?part=snippet,contentDetails&chart=mostPopular&maxResults=24&regionCode=US",v,e))return false;const V& rows=Get(v,"items");if(rows.is<A>())for(size_t i=0;i<rows.get<A>().size();i++){const V& q=rows.get<A>()[i];const V& s=Get(q,"snippet");Video a;a.id=S(q,"id");a.title=S(s,"title");a.channel=S(s,"channelTitle");a.channelId=S(s,"channelId");a.description=S(s,"description");a.thumb=Thumbnail(s);if(VideoID(a.id)){Remember(a);out.push_back(m_videos[a.id]);}}return true;}

#include "YouTubeStreams.inc"
bool Client::Player(const std::string& id,V& out,std::string& e,int profile){
 if(!VideoID(id)){e="Invalid video ID.";return false;}
 if(profile==0&&m_playerID==id&&Now()-m_playerAt>=0&&Now()-m_playerAt<45){out=m_playerCache;m_mediaAgent="com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip";return true;}
 // These public client descriptors track the upstream extractor reference. A
 // YouTube Data API OAuth grant is not a YouTube TV playback session. Never
 // send the account bearer to this unofficial, guest-only playback endpoint.
 std::string version="21.26.364",agent="com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip";
 std::string name="ANDROID",number="3";
 if(profile==1){
  name="WEB_EMBEDDED_PLAYER";number="56";
  agent="Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/15.5 Safari/605.1.15";
  if(m_webVersion.empty()||(m_script&&(m_signatureTimestamp==0||m_scriptCode.empty()||Now()-m_scriptAt<0||Now()-m_scriptAt>=21600))){
   std::vector<std::string> heads;heads.push_back("User-Agent: "+agent);
   Reply page=m_http.Send("GET","https://www.youtube.com/embed/"+id+"?hl=en","",heads);
   if(!page.error.empty()){e=page.error;return false;}
   const std::string key="\"INNERTUBE_CLIENT_VERSION\"";size_t k=page.body.find(key);
   if(k!=std::string::npos){k=page.body.find(':',k+key.size());if(k!=std::string::npos){k=page.body.find('"',k+1);size_t end=k==std::string::npos?k:page.body.find('"',k+1);if(k!=std::string::npos&&end!=std::string::npos&&end-k<65)m_webVersion=page.body.substr(k+1,end-k-1);}}
   if(page.status!=200||m_webVersion.empty()||m_webVersion.find_first_not_of("0123456789.")!=std::string::npos){m_webVersion.clear();e="Could not read the current embedded player version.";return false;}
   if(m_script&&!LoadPlayerCode(id,ScriptAddress(page.body),e))return false;
  }
  version=m_webVersion;
 }
 O client;client["clientName"]=V(name);client["clientVersion"]=V(version);client["userAgent"]=V(agent);client["hl"]=V("en");client["gl"]=V("US");
 if(profile==0){client["androidSdkVersion"]=V(30.0);client["osName"]=V("Android");client["osVersion"]=V("11");}
 O ctx;ctx["client"]=V(client);if(profile==1){O third;third["embedUrl"]=V("https://www.youtube.com/");ctx["thirdParty"]=V(third);}
 O body;body["context"]=V(ctx);body["videoId"]=V(id);
 if(profile==1){O playback,content;content["html5Preference"]=V("HTML5_PREF_WANTS");if(m_signatureTimestamp>0)content["signatureTimestamp"]=V((double)m_signatureTimestamp);playback["contentPlaybackContext"]=V(content);body["playbackContext"]=V(playback);}body["contentCheckOk"]=V(true);body["racyCheckOk"]=V(true);
 std::vector<std::string> heads;heads.push_back("User-Agent: "+agent);heads.push_back("X-YouTube-Client-Name: "+number);heads.push_back("X-YouTube-Client-Version: "+version);
 m_http.Trace("Player request: "+name+" version="+version);
 if(!JSONRequest("POST","https://www.youtube.com/youtubei/v1/player?prettyPrint=false",V(body).serialize(),false,out,e,"application/json",heads))return false;
 m_mediaAgent=agent;
 m_http.Trace("Player response: "+S(Get(out,"playabilityStatus"),"status"));
 if(profile==0){m_playerCache=out;m_playerID=id;m_playerAt=Now();}
 return true;
}
bool Client::Detail(const std::string& id,Video& video,V* player,std::string& e){
 if(!VideoID(id)){e="Invalid video ID.";return false;}
 std::map<std::string,Video>::const_iterator known=m_videos.find(id);Video v;if(known!=m_videos.end())v=known->second;v.id=id;
 V p;bool fetched=Player(id,p,e);if(player)*player=p;
 if(fetched){
  const V& d=Get(p,"videoDetails");
  if(!S(d,"title").empty())v.title=S(d,"title");
  if(!S(d,"author").empty())v.channel=S(d,"author");
  if(!S(d,"channelId").empty())v.channelId=S(d,"channelId");
  if(!S(d,"shortDescription").empty())v.description=S(d,"shortDescription");
  if(N(d,"lengthSeconds")>0)v.duration=N(d,"lengthSeconds");
  std::string thumb=Thumbnail(d);if(!thumb.empty())v.thumb=thumb;
 }
 if(v.title.empty()){
  if(e.empty())e=S(Get(p,"playabilityStatus"),"reason");
  if(e.empty())e="YouTube returned no metadata for this video.";
  return false;
 }
 Remember(v);video=m_videos[id];e.clear();return true;
}
bool Client::Prepare(const std::string& id,int maxHeight,std::string& xml,std::string& e,
                     int minimumHeight,bool preferHD,double startSeconds,bool combinedOnly){
 struct ScriptReset {PlayerScript* script;ScriptReset(PlayerScript* p):script(p){}~ScriptReset(){if(script)script->Reset();}} resetScript(m_script);
 delete m_sabrReady;m_sabrReady=0;
 std::string firstFailure,lowAgent,explanation;V p;Video video;StreamChoice selected,low;
 if(!Detail(id,video,0,e)){m_lastPlayback=e;return false;}
 if(combinedOnly)m_http.Trace("Playback mode: Direct MP4 (up to "+Num(maxHeight)+"p).");
 const int profileCount=combinedOnly?1:2;
 for(int profile=0;profile<profileCount;profile++){
  if(!Player(id,p,e,profile)){if(firstFailure.empty())firstFailure=e;break;}
  if(S(Get(p,"playabilityStatus"),"status")!="OK"){e=S(Get(p,"playabilityStatus"),"reason");if(firstFailure.empty())firstFailure=e;break;}
  int offered=0,direct=0,ciphered=0,aac=0,accessibleHD=0;const char* types[]={"formats","adaptiveFormats"};
  for(int k=0;k<2;k++){const V& fs=Get(Get(p,"streamingData"),types[k]);if(fs.is<A>())for(size_t i=0;i<fs.get<A>().size();i++){const V& f=fs.get<A>()[i];if(S(f,"mimeType").find("avc1")!=std::string::npos){offered=std::max(offered,(int)N(f,"height"));if(N(f,"height")>=720&&(MediaURL(S(f,"url"))||!S(f,"signatureCipher").empty()||!S(f,"cipher").empty()))accessibleHD++;}if(MediaURL(S(f,"url")))direct++;if(!S(f,"signatureCipher").empty()||!S(f,"cipher").empty())ciphered++;if(S(f,"mimeType").find("mp4a.40.2")!=std::string::npos)aac++;}}
  explanation="AVC offered up to "+Num(offered)+"p; direct="+Num(direct)+" ciphered="+Num(ciphered)+" AAC-LC="+Num(aac);
  if(!S(Get(p,"streamingData"),"serverAbrStreamingUrl").empty())explanation+="; SABR offered";
  m_http.Trace(explanation);
  std::string decoderError;
  if(!combinedOnly&&!ResolveStreams(id,p,maxHeight,decoderError)&&!decoderError.empty()){
   m_http.Trace("Player decoder: "+decoderError);
   explanation+="; "+decoderError;
  }
  StreamChoice choice;
  const bool directChoice=SelectPlayback(p,choice,e,maxHeight,combinedOnly);
  if(!combinedOnly&&(!directChoice||(preferHD&&choice.height<maxHeight))&&!S(Get(p,"streamingData"),"serverAbrStreamingUrl").empty()){
   StreamChoice sabr;std::string why;
   if(PrepareSabr(id,p,maxHeight,(std::max)(minimumHeight,choice.height+1),startSeconds,sabr,why)){selected=sabr;explanation+="; selected SABR AVC/AAC";break;}
   if(!why.empty()){m_http.Trace("SABR preparation: "+why);explanation+="; "+why;if(firstFailure.empty())firstFailure=why;}
  }
  if(!directChoice){
   if(firstFailure.empty()){
    firstFailure=combinedOnly?"YouTube offered no direct H.264/AAC MP4 up to "+Num(maxHeight)+"p.":
                              (decoderError.empty()?e:decoderError);
   }
   continue;
  }
  bool verified=false,stop=false;
  for(int attempt=0;attempt<2;attempt++){
   std::vector<std::string> heads;heads.push_back("Range: bytes=0-1023");heads.push_back("User-Agent: "+m_mediaAgent);
   Reply probe=m_http.Send("GET",choice.video,"",heads);verified=CheckMediaReply(probe,e);
   if(verified&&!choice.audio.empty()){probe=m_http.Send("GET",choice.audio,"",heads);verified=CheckMediaReply(probe,e);}
   if(verified)break;m_http.Trace("Media probe failed: "+e);if(firstFailure.empty())firstFailure=e;
   if(!probe.error.empty()||probe.status==429||probe.status>=500){stop=true;break;}if(choice.audio.empty())break;
   std::string combined;if(!SelectStream(p,combined,e,maxHeight))break;choice=StreamChoice();choice.video=combined;
   const V& fs=Get(Get(p,"streamingData"),"formats");if(fs.is<A>())for(size_t k=0;k<fs.get<A>().size();k++)if(S(fs.get<A>()[k],"url")==combined){choice.height=(int)N(fs.get<A>()[k],"height");choice.fps=(int)N(fs.get<A>()[k],"fps");}
  }
  if(verified){
   if(choice.height>low.height){low=choice;lowAgent=m_mediaAgent;}
   if(choice.height>=maxHeight||!preferHD){selected=choice;break;}
   m_http.Trace("Trying the embedded response for higher quality before accepting "+Num(choice.height)+"p.");
  }
  if(stop)break;
 }
 if(selected.video.empty()&&!low.video.empty()){selected=low;m_mediaAgent=lowAgent;}
 if(selected.video.empty()||(minimumHeight>0&&selected.height<minimumHeight)){
  e=minimumHeight>0&&!selected.video.empty()?"Requested "+Num(minimumHeight)+"p, but the highest verified compatible stream was "+Num(selected.height)+"p. Choose Best available to allow a lower resolution.":firstFailure;
  if(e.empty())e="YouTube offered no usable H.264/AAC stream.";
  if(!selected.video.empty()&&!firstFailure.empty())e+=" "+firstFailure;if(!explanation.empty())e+=" "+explanation;m_lastPlayback=e;m_http.Trace("Playback preparation failed: "+e);return false;
 }
 StreamChoice choice=selected;
 m_segments.clear();m_sponsorStatus=(m_sponsors||m_intros||m_outros)?"Waiting for segment lookup":"Off";
  if(m_sponsors||m_intros||m_outros){
   V seg;std::string failure;
   if(JSONRequest("GET","https://sponsor.ajay.app/api/skipSegments?videoID="+Encode(id)+"&categories="+Encode("[\"sponsor\",\"intro\",\"outro\"]"),"",false,seg,failure))m_segments=ParseSegments(seg,m_sponsors,m_intros,m_outros,video.duration);
   else if(m_lastStatus!=404)m_sponsorStatus="Lookup failed: "+failure;
   if(m_sponsorStatus.find("Lookup failed:")!=0)m_sponsorStatus=m_segments.empty()?"On, no matching segments":"On, "+Num((double)m_segments.size())+" segments loaded";
   if(!failure.empty()&&m_lastStatus!=404)m_http.Trace("SponsorBlock unavailable: "+failure);
  }
 m_lastPlayback=Num(choice.height)+"p "+(m_sabrReady?"SABR AVC/AAC segments":choice.audio.empty()?"combined MP4":"separate AVC/AAC streams")+"; media headers verified";
 std::string notice;if(preferHD&&choice.height<maxHeight)notice="Best available: "+Num(choice.height)+"p. "+explanation;
 if(!notice.empty())m_lastPlayback+="; "+notice;m_http.Trace("Prepared "+m_lastPlayback);
 xml="<prepared>"+Tag("url",choice.video)+Tag("audio",choice.audio)+Tag("height",Num(choice.height))+Tag("fps",Num(choice.fps))+Tag("notice",notice)+Tag("sponsor",m_sponsorStatus)+Tag("segments",Num((double)m_segments.size()))+Tag("session",id)+Tag("startseconds",m_sabrReady?Num(m_sabrReady->StartMs()/1000.0):"0")+"</prepared>";e.clear();return true;
}
bool Client::Diagnostics(std::string& xml,std::string& e){
 std::vector<std::string> heads;
 Reply youtube=m_http.Send("GET","https://www.youtube.com/robots.txt","",heads);
 Reply google=m_http.Send("GET","https://accounts.google.com/.well-known/openid-configuration","",heads);
 Reply sponsor=m_http.Send("GET","https://sponsor.ajay.app/api/skipSegments?videoID=jNQXAC9IVRw","",heads);
 std::string yt=youtube.error.empty()?"HTTP "+Num(youtube.status):youtube.error;
 std::string go=google.error.empty()?"HTTP "+Num(google.status):google.error;
 std::string sb=sponsor.error.empty()?"HTTP "+Num(sponsor.status):sponsor.error;
 m_http.Trace("Connection test: YouTube "+yt+"; Google "+go+"; SponsorBlock "+sb);
 m_http.Trace("OAuth configured="+std::string(m_client.empty()?"no":"yes")+"; account="+(SignedIn()?"connected":"signed out")+"; clock="+Num(Now()));
 m_http.Trace("Last playback: "+(m_lastPlayback.empty()?"not attempted":m_lastPlayback));
 xml="<diagnostics>"+Tag("youtube",yt)+Tag("google",go)+Tag("sponsor",sb)+Tag("playback",m_lastPlayback)+"</diagnostics>";
 e.clear();return true;
}
std::string Client::Item(const Video& v,const std::string& element){return "<"+element+" folder=\"true\">"+Tag("id",v.id)+Tag("label",v.title)+Tag("title",v.title)+Tag("type","Movie")+Tag("path","jellyfin://detail/"+v.id+"/")+Tag("thumb",v.thumb)+Tag("backdrop",v.thumb)+Tag("plot",v.description)+Tag("genres",v.channel)+Tag("credits",v.channel)+Tag("duration",Num(v.duration))+Tag("runtime",Num((int)(v.duration/60)))+Tag("resume",Num(v.resume*10000000))+"</"+element+">";}
std::string Client::Directory(const std::vector<Video>& rows,const std::string& title){std::string x="<directory version=\"1\" layout=\"landscape\" title=\""+Escape(title)+"\">";for(size_t i=0;i<rows.size();i++)x+=Item(rows[i]);return x+"</directory>";}

bool Client::Login(const std::string& route,std::string& xml,std::string& e){
 const std::string path=route.substr(0,route.find('?'));
 if(path=="/v1/auth/reload"){
  std::string config=m_store.Read("google");if(!config.empty()&&!ImportGoogleConfig(config,e))return false;
  xml="<auth>"+Tag("configured",m_client.empty()?"false":"true")+Tag("status",SignedIn()?"authorized":"signed-out")+"</auth>";return true;
 }
 if(path=="/v1/auth/config"){
  std::string id=Parameter(route,"client_id"),secret=Parameter(route,"client_secret");
  if(id.empty()||id.size()>512||secret.size()>512||id.find_first_of("\r\n\t ")!=std::string::npos||secret.find_first_of("\r\n")!=std::string::npos){e="Enter your Google TV app OAuth client ID.";return false;}
  if(id!=m_client||secret!=m_secret){
   ClearLogin();if(!SaveAccount()){e="Could not clear the previous Google account. Check the app folder.";return false;}
  }
  O g;g["client_id"]=V(id);g["client_secret"]=V(secret);
  if(!m_store.Write("google",V(g).serialize())){e="Could not save Google app configuration.";return false;}
  m_client=id;m_secret=secret;xml="<auth><status>configured</status></auth>";return true;
 }
 if(path=="/v1/auth/signout"||path=="/v1/auth/cancel"){
  if(path=="/v1/auth/signout"){ClearLogin();if(!SaveAccount()){e="Could not remove the saved account.";return false;}}
  else{m_device.clear();m_userCode.clear();m_verify.clear();m_deviceExpiry=0;m_pollAt=0;}
  xml="<auth><status>signed-out</status></auth>";return true;
 }
 if(path=="/v1/auth/status"){
  xml="<auth>"+Tag("status",SignedIn()?"authorized":"signed-out")+Tag("name",m_name)+Tag("configured",m_client.empty()?"false":"true")+"</auth>";return true;
 }
 if(path!="/v1/auth/start"&&path!="/v1/auth/poll"){e="Unknown sign-in request.";return false;}
 if(m_client.empty()){e="Import the Google TV OAuth setup JSON containing your client ID first using Account > Import Google setup. No Google app credentials are embedded in this client.";return false;}
 V v;std::string body;
 if(path=="/v1/auth/start"){
  m_device.clear();m_userCode.clear();m_verify.clear();
  m_deviceScope=Parameter(route,"manage")=="1"?"https://www.googleapis.com/auth/youtube":"https://www.googleapis.com/auth/youtube.readonly";
  body="client_id="+Encode(m_client)+"&scope="+Encode(m_deviceScope);
  if(!JSONRequest("POST","https://oauth2.googleapis.com/device/code",body,false,v,e,"application/x-www-form-urlencoded")){
   std::string why=S(v,"error");if(why=="invalid_client"||why=="unauthorized_client")e="Google did not accept this TV OAuth client. Import a client created as TVs and Limited Input devices.";
   else if(why=="invalid_scope")e="Google did not accept the account permissions. Check the YouTube API and OAuth consent setup.";return false;
  }
  std::string verify=S(v,"verification_url");if(verify.empty())verify=S(v,"verification_uri");
  if(verify!="https://www.google.com/device"&&verify!="https://google.com/device"&&verify!="https://www.youtube.com/activate"&&verify!="https://accounts.google.com/o/oauth2/device/usercode"){e="Google returned an unexpected authorization page.";return false;}
  std::string device=S(v,"device_code"),code=S(v,"user_code");double life=N(v,"expires_in");
  if(device.empty()||device.size()>8192||code.empty()||code.size()>128||life<=0||life>86400){e="Google returned an incomplete device authorization.";return false;}
  m_device=device;m_userCode=code;m_verify=verify;m_interval=std::max(5,std::min(300,(int)N(v,"interval")));
  m_deviceExpiry=Now()+life;m_pollAt=Now()+m_interval;
  std::string complete=S(v,"verification_uri_complete");
  if(complete.empty())complete=S(v,"verification_url_complete");
  if(!complete.empty()){
   size_t query=complete.find('?');std::string base=complete.substr(0,query);
   if(complete.size()>1024||base!=m_verify||Host(complete)!=Host(m_verify)||complete.find('#')!=std::string::npos)complete.clear();
  }
  xml="<auth>"+Tag("status","pending")+Tag("code",m_userCode)+Tag("url",m_verify)+Tag("qr",complete.empty()?m_verify:complete)+Tag("complete",complete.empty()?"false":"true")+Tag("expires",Num(life))+Tag("interval",Num(m_interval))+"</auth>";return true;
 }
 if(m_device.empty()||m_deviceExpiry<=Now()){m_device.clear();e="The sign-in code expired. Start sign-in again.";return false;}
 if(m_pollAt>Now()){xml="<auth><status>pending</status>"+Tag("interval",Num(std::ceil(m_pollAt-Now())))+"</auth>";return true;}
 body="client_id="+Encode(m_client)+"&device_code="+Encode(m_device)+"&grant_type="+Encode("urn:ietf:params:oauth:grant-type:device_code");
 if(!m_secret.empty())body+="&client_secret="+Encode(m_secret);
 m_pollAt=Now()+m_interval;
 if(!JSONRequest("POST","https://oauth2.googleapis.com/token",body,false,v,e,"application/x-www-form-urlencoded")){
  std::string why=S(v,"error");
  bool transient=m_lastStatus==0||m_lastStatus==429||m_lastStatus>=500;
  if(why=="authorization_pending"||why=="slow_down"||transient){
   if(why=="slow_down")m_interval=std::min(300,m_interval+5);
   else if(transient)m_interval=std::min(60,m_interval*2);
   m_pollAt=Now()+m_interval;
   xml="<auth><status>pending</status>"+Tag("interval",Num(m_interval));
   if(transient){m_http.Trace("Sign-in poll will retry after a temporary network or server failure.");xml+=Tag("warning","Connection interrupted. Waiting to retry sign-in.");}
   xml+="</auth>";e.clear();return true;
  }
  m_device.clear();return false;
 }
 std::string access=S(v,"access_token");double life=N(v,"expires_in");
 if(access.empty()||access.size()>8192||access.find_first_of("\r\n")!=std::string::npos||life<=0){m_device.clear();e="Google returned an incomplete account token.";return false;}
 m_access=access;m_refresh=S(v,"refresh_token");m_expiry=Now()+life;m_device.clear();m_userCode.clear();m_name="Google account";m_scope=S(v,"scope").empty()?m_deviceScope:S(v,"scope");m_votesCache.clear();
 if(!SaveAccount()){ClearLogin();e="Could not save the account. Check app folder permissions.";return false;}
 xml="<auth><status>authorized</status></auth>";return true;
}
#include "YouTubeCatalog.inc"
#include "YouTubeActions.inc"

bool Client::Handle(const std::string& route,std::string& xml,std::string& e){
 xml.clear();e.clear();if(route.size()>4096){e="Request was too large.";return false;}
 if(route.find("/v1/auth/")==0)return Login(route,xml,e);
 if(route.find("/v1/comments.xml")==0)return Comments(route,xml,e);
 if(route.find("/v1/library.xml")==0)return Library(xml,e);
 if(route.find("/v1/votes.xml")==0)return Votes(Parameter(route,"id"),xml,e);
 if(route.find("/v1/subscription.xml")==0||route.find("/v1/subscribe")==0)return Subscription(route,xml,e);
 if(route.find("/v1/rating")==0||route.find("/v1/save")==0||route.find("/v1/playlists.xml")==0)return AccountAction(route,xml,e);
 if(route.find("/v1/preferences") ==0){if(Parameter(route,"sponsor")!="")m_sponsors=Parameter(route,"sponsor")=="1";if(Parameter(route,"intro")!="")m_intros=Parameter(route,"intro")=="1";if(Parameter(route,"outro")!="")m_outros=Parameter(route,"outro")=="1";if(!SavePreferences()){e="Could not save settings.";return false;}xml="<preferences>"+Tag("sponsor",m_sponsors?"true":"false")+Tag("intro",m_intros?"true":"false")+Tag("outro",m_outros?"true":"false")+"</preferences>";return true;}
 if(route.find("/v1/branding.xml")==0){xml="<branding><server>YouTube360</server></branding>";return true;}
 if(route.find("/v1/event")==0){std::string id=Parameter(route,"session");double at=std::atof(Parameter(route,"seconds").c_str());if(VideoID(id)&&at>=0&&at<=604800&&m_videos.find(id)!=m_videos.end()){m_videos[id].resume=at;m_history.erase(std::remove(m_history.begin(),m_history.end(),id),m_history.end());m_history.insert(m_history.begin(),id);if(m_history.size()>100)m_history.resize(100);if(!SaveHistory()){e="Could not save watch position.";return false;}}xml="<event><ok>true</ok></event>";return true;}
 if(route.find("/v1/session.xml")==0){xml="<session><error>Playback could not be opened. Check youtube360.log.</error></session>";return true;}
 if(route.find("/v1/details.xml")==0){Video a;if(!Detail(Parameter(route,"id"),a,NULL,e))return false;xml="<details>"+Tag("id",a.id)+Tag("type","Movie")+Tag("title",a.title)+Tag("plot",a.description)+Tag("poster",a.thumb)+Tag("backdrop",a.thumb)+Tag("credits",a.channel)+Tag("channel",a.channel)+Tag("channelId",a.channelId)+Tag("duration",Num(a.duration))+Tag("runtime",Num((int)(a.duration/60)))+Tag("resume",Num(a.resume*10000000))+"<subtitles><track index=\"-1\">Off</track></subtitles></details>";return true;}

 if(route.find("/v1/prepare.xml")==0){
  const std::string q=Parameter(route,"quality");
  const bool combinedOnly=q=="direct-mp4";
  const int maxHeight=combinedOnly||q=="360p"?360:q=="480p"?480:(q=="1080p"||q=="original")?1080:720;
  return Prepare(Parameter(route,"id"),maxHeight,xml,e,q=="1080p"?1080:q=="720p"?720:0,
                 q=="original"||q=="1080p"||q=="720p",
                 std::atof(Parameter(route,"start").c_str())/10000000.0,combinedOnly);
 }
 if(route.find("/v1/diagnostics")==0)return Diagnostics(xml,e);
 if(route.find("/v1/home.xml")==0){if(!Parameter(route,"category").empty())return Category(Parameter(route,"category"),xml,e);std::vector<Video> popular;std::string browseError;bool available=Popular(popular,browseError);if(!available&&m_history.empty()){e=browseError;return false;}std::vector<Video> history,resume;for(size_t i=0;i<m_history.size()&&i<24;i++){Video v=m_videos[m_history[i]];history.push_back(v);if(v.resume>5&&(v.duration<=0||v.resume<v.duration-10))resume.push_back(v);}std::string menus="<directory version=\"1\" layout=\"landscape\">";
 const char* paths[]={"subscriptions","playlists","liked","history"};const char* labels[]={"Subscriptions","Playlists","Liked videos","Watch history"};
 for(int i=0;i<4;i++)menus+="<item folder=\"true\">"+Tag("id",paths[i])+Tag("label",labels[i])+Tag("title",labels[i])+Tag("type","Folder")+Tag("path",std::string("jellyfin://")+paths[i]+"/")+"</item>";
 menus+="</directory>";xml="<home><server>YouTube360</server><section id=\"views\">"+menus+"</section><section id=\"resume\">"+Directory(resume,"Continue watching")+"</section><section id=\"movies\">"+Directory(popular,SignedIn()?"Popular on YouTube":"Discover")+"</section><section id=\"shows\">"+Directory(history,"Your watch history")+"</section><showcase>";for(size_t i=0;i<popular.size()&&i<8;i++)xml+=Item(popular[i],"slide");xml+="</showcase></home>";return true;}
 if(route.find("/v1/list.xml")==0){
  std::string path=Parameter(route,"path"),which,argument;
  if(path.find("jellyfin://channelsearch/")==0){std::string q=path.substr(std::string("jellyfin://channelsearch/").size());if(!q.empty()&&q[q.size()-1]=='/')q.resize(q.size()-1);return SearchChannels(Decode(q),xml,e);}
  if(path.find("jellyfin://channel/")==0){std::string id=path.substr(19);if(!id.empty()&&id[id.size()-1]=='/')id.resize(id.size()-1);return ChannelPage(Decode(id),xml,e);}
  if(path=="jellyfin://library/"){
   const char* paths[]={"history","playlists","liked","subscriptions"};const char* labels[]={"Watch history","Playlists","Liked videos","Subscriptions"};
   xml="<directory version=\"1\" layout=\"landscape\" title=\"Library\">";
   for(int i=0;i<4;i++)xml+="<item folder=\"true\">"+Tag("id",paths[i])+Tag("label",labels[i])+Tag("title",labels[i])+Tag("type","Folder")+Tag("path",std::string("jellyfin://")+paths[i]+"/")+"</item>";
   xml+="</directory>";return true;
  }

  const char* roots[]={"subscriptions","playlists","liked","channel","playlist"};
  for(int k=0;k<5;k++){std::string prefix=std::string("jellyfin://")+roots[k]+"/";if(path.find(prefix)==0){which=roots[k];argument=path.substr(prefix.size());if(!argument.empty()&&argument[argument.size()-1]=='/')argument.resize(argument.size()-1);argument=Decode(argument);}}
  if(!which.empty()){
   V response;std::string title,items;
   if(which=="subscriptions"||which=="playlists"){
    title=which=="subscriptions"?"Your subscriptions":"Your playlists";
    if(!API(which+"?part=snippet&mine=true&maxResults=50",response,e))return false;
    const V& rows=Get(response,"items");
    if(rows.is<A>())for(size_t i=0;i<rows.get<A>().size();i++){
     const V& row=rows.get<A>()[i];const V& snip=Get(row,"snippet");
     std::string id=which=="subscriptions"?S(Get(snip,"resourceId"),"channelId"):S(row,"id");
     if(id.empty()||id.size()>200)continue;
     items+="<item folder=\"true\">"+Tag("id",id)+Tag("label",S(snip,"title"))+Tag("title",S(snip,"title"))+Tag("plot",S(snip,"description"))+Tag("type","Folder")+Tag("path",std::string("jellyfin://")+(which=="subscriptions"?"channel/":"playlist/")+Encode(id)+"/")+Tag("thumb",Thumbnail(snip))+"</item>";
    }
    xml="<directory version=\"1\" layout=\"landscape\" title=\""+Escape(title)+"\">"+items+"</directory>";return true;
   }
   if(which=="channel"||which=="liked"){
    std::string endpoint=which=="liked"?"channels?part=contentDetails&mine=true":"channels?part=contentDetails&id="+Encode(argument);
    if(!API(endpoint,response,e))return false;
    const V& channels=Get(response,"items");
    if(!channels.is<A>()||channels.get<A>().empty()){e="No channel playlist is available.";return false;}
    const V& lists=Get(Get(channels.get<A>()[0],"contentDetails"),"relatedPlaylists");
    argument=S(lists,which=="liked"?"likes":"uploads");
   }
   title=which=="liked"?"Liked videos":"Channel videos";
   if(!API("playlistItems?part=snippet,contentDetails&maxResults=50&playlistId="+Encode(argument),response,e))return false;
   std::vector<Video> videos;const V& rows=Get(response,"items");
   if(rows.is<A>())for(size_t i=0;i<rows.get<A>().size();i++){const V& row=rows.get<A>()[i];const V& snip=Get(row,"snippet");Video a;a.id=S(Get(row,"contentDetails"),"videoId");a.title=S(snip,"title");a.channel=S(snip,"videoOwnerChannelTitle");a.channelId=S(snip,"videoOwnerChannelId");a.description=S(snip,"description");a.thumb=Thumbnail(snip);if(VideoID(a.id)){Remember(a);videos.push_back(m_videos[a.id]);}}
   xml=Directory(videos,title);return true;
  }
 }
 if(route.find("/v1/list.xml")==0){std::string path=Parameter(route,"path");std::vector<Video> videos;std::string title="YouTube";if(path.find("jellyfin://search/")==0){std::string q=path.substr(18);if(!q.empty()&&q[q.size()-1]=='/')q.resize(q.size()-1);q=Decode(q);title="Search results";if(!Search(q,videos,e))return false;}else if(path.find("jellyfin://history/")==0){title="Watch history";for(size_t i=0;i<m_history.size();i++)videos.push_back(m_videos[m_history[i]]);}else if(path.find("jellyfin://suggestions/")==0){std::string id=path.substr(23);if(!id.empty()&&id[id.size()-1]=='/')id.resize(id.size()-1);title="More to watch";if(!Suggest(id,videos,e))return false;}else{title=SignedIn()?"Popular on YouTube":"Discover";if(!Popular(videos,e))return false;}xml=Directory(videos,title);return true;}
 e="This feature is not available in the standalone test client.";return false;
}
}
