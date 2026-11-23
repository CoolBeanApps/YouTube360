// Signature and n-parameter transforms run locally. No external decoder service.
static bool PlayerScriptURL(const std::string& url){const std::string prefix="https://www.youtube.com/s/player/";return url.compare(0,prefix.size(),prefix)==0&&url.size()<512&&url.size()>8&&url.compare(url.size()-7,7,"base.js")==0&&url.substr(prefix.size()).find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-")==std::string::npos&&url.find("..",prefix.size())==std::string::npos;}
static std::string CompatiblePlayerURL(std::string url){
 // Google serves an ES5 sibling for older runtimes under the same player hash.
 size_t at=url.find("_es6.");if(at!=std::string::npos)url.erase(at,4);return url;
}
static std::string ScriptAddress(const std::string& html){
 std::string text=html;size_t escape=0;while((escape=text.find("\\/",escape))!=std::string::npos)text.erase(escape,1);
 size_t at=0;for(int attempt=0;attempt<64;attempt++){
  size_t first=text.find("/s/player/",at);if(first==std::string::npos)break;size_t last=text.find_first_of("\"'<> \r\n",first);if(last==std::string::npos)last=text.size();
  std::string u="https://www.youtube.com"+text.substr(first,last-first);if(PlayerScriptURL(u))return u;at=first+10;
 }return "";
}
static std::string URLParameter(const std::string& url,const std::string& key,const std::string& value){
 size_t q=url.find('?');std::string out=url.substr(0,q);if(q==std::string::npos)return out+"?"+Encode(key)+"="+Encode(value);
 bool first=true,found=false;size_t at=q+1;out+='?';
 while(at<url.size()){size_t end=url.find('&',at);if(end==std::string::npos)end=url.size();size_t equal=url.find('=',at);std::string name=Decode(url.substr(at,(equal<end?equal:end)-at));if(!first)out+='&';first=false;if(name==key){out+=Encode(key)+"="+Encode(value);found=true;}else out.append(url,at,end-at);at=end+1;}
 if(!found){if(!first)out+='&';out+=Encode(key)+"="+Encode(value);}return out;
}
static bool Candidate(const V& f,int maxHeight){
 if(!S(f,"drmTrackType").empty()||Get(f,"drmFamilies").is<A>())return false;
 std::string mime=S(f,"mimeType");bool audio=mime.find("audio/mp4")==0&&mime.find("mp4a.40.2")!=std::string::npos&&N(f,"audioChannels")<=2&&N(f,"bitrate")<=160000;
 bool video=mime.find("video/mp4")==0&&mime.find("avc1")!=std::string::npos&&N(f,"height")>0&&N(f,"height")<=std::min(1080,maxHeight)&&N(f,"fps")<=30&&N(f,"width")<=1920;
 return audio||video;
}
static int ScriptStamp(const std::string& code){
 const char* keys[]={"signatureTimestamp","sts"};
 for(int k=0;k<2;k++){size_t at=0;while((at=code.find(keys[k],at))!=std::string::npos){at+=std::strlen(keys[k]);size_t n=at;if(n<code.size()&&(code[n]=='"'||code[n]=='\''))n++;while(n<code.size()&&std::isspace((unsigned char)code[n]))n++;if(n>=code.size()||code[n++]!=':')continue;while(n<code.size()&&std::isspace((unsigned char)code[n]))n++;size_t first=n;while(n<code.size()&&std::isdigit((unsigned char)code[n]))n++;if(n-first>=5&&n-first<=6){int stamp=std::atoi(code.substr(first,n-first).c_str());if(stamp>10000)return stamp;}}}return 0;
}
bool Client::LoadPlayerCode(const std::string& id,const std::string& requested,std::string& error){
 std::string supplied=CompatiblePlayerURL(requested);
 if(!m_script){error="The on-console player decoder is unavailable.";return false;}
 if(PlayerScriptURL(supplied)&&!m_scriptURL.empty()&&m_scriptURL!=supplied){m_scriptCode.clear();m_scriptAt=0;}
 if(m_scriptCode.empty()){
  V cache;std::string why;if(ParseJSON(m_store.Read("player"),cache,why)&&N(cache,"schema")==2&&PlayerScriptURL(S(cache,"url"))&&(!PlayerScriptURL(supplied)||S(cache,"url")==supplied)&&Now()-N(cache,"at")>=0&&Now()-N(cache,"at")<21600){m_scriptURL=S(cache,"url");m_scriptCode=S(cache,"code");m_scriptAt=N(cache,"at");m_signatureTimestamp=(int)N(cache,"sts");}
 }
 if(m_scriptCode.empty()||Now()-m_scriptAt<0||Now()-m_scriptAt>=21600){
  std::vector<std::string> headers;headers.push_back("User-Agent: Mozilla/5.0");m_scriptURL=PlayerScriptURL(supplied)?supplied:"";
  if(m_scriptURL.empty()){
   Reply page=m_http.Send("GET","https://www.youtube.com/embed/"+id+"?hl=en","",headers);
   if(!page.error.empty()){error=page.error;return false;}if(page.status!=200){error="The YouTube player page returned HTTP "+Num(page.status);return false;}
   m_scriptURL=CompatiblePlayerURL(ScriptAddress(page.body));
  }
  if(m_scriptURL.empty()){error="The YouTube player script address was not provided.";return false;}
  Reply js=m_http.Send("GET",m_scriptURL,"",headers);if(!js.error.empty()){error=js.error;return false;}if(js.status!=200){error="The player script returned HTTP "+Num(js.status);return false;}
  if(!m_script->Prepare(js.body,m_scriptCode,error)){m_scriptCode.clear();return false;}m_scriptAt=Now();m_signatureTimestamp=ScriptStamp(js.body);
  O cache;cache["schema"]=V(2.0);cache["sts"]=V((double)m_signatureTimestamp);cache["url"]=V(m_scriptURL);cache["at"]=V(m_scriptAt);cache["code"]=V(m_scriptCode);if(!m_store.Write("player",V(cache).serialize()))m_http.Trace("Player decoder cache could not be saved; continuing in memory.");
  m_http.Trace("Player JavaScript transforms prepared on console.");
 }
 return !m_scriptCode.empty();
}
bool Client::ResolveStreams(const std::string& id,V& player,int maxHeight,std::string& error){
 error.clear();V& streaming=player.get<O>()["streamingData"];if(!streaming.is<O>())return true;const char* kinds[]={"formats","adaptiveFormats"};bool needed=false;
 for(int k=0;k<2;k++){const V& rows=Get(streaming,kinds[k]);if(rows.is<A>())for(size_t n=0;n<rows.get<A>().size();n++)if(Candidate(rows.get<A>()[n],maxHeight)&&(!S(rows.get<A>()[n],"signatureCipher").empty()||!S(rows.get<A>()[n],"cipher").empty()||(MediaURL(S(rows.get<A>()[n],"url"))&&!Parameter(S(rows.get<A>()[n],"url"),"n").empty())))needed=true;}
 if(!needed)return true;if(!m_script){error="The on-console player decoder is unavailable.";return false;}
 std::string supplied=CompatiblePlayerURL(S(Get(player,"assets"),"js"));if(supplied.compare(0,10,"/s/player/")==0)supplied="https://www.youtube.com"+supplied;
 if(!LoadPlayerCode(id,supplied,error))return false;
 if(!m_script->Load(m_scriptCode,error)){m_scriptCode.clear();m_store.Write("player","");return false;}
 unsigned resolved=0;
 for(int k=0;k<2;k++){
  V& rows=streaming.get<O>()[kinds[k]];if(!rows.is<A>())continue;
  for(size_t n=0;n<rows.get<A>().size();n++){
   V& f=rows.get<A>()[n];if(!f.is<O>()||!Candidate(f,maxHeight))continue;
   std::string cipher=S(f,"signatureCipher");if(cipher.empty())cipher=S(f,"cipher");if(cipher.empty()&&Parameter(S(f,"url"),"n").empty())continue;
   std::string url=cipher.empty()?S(f,"url"):Parameter("?"+cipher,"url");std::string sig=Parameter("?"+cipher,"s"),sp=Parameter("?"+cipher,"sp");if(sp.empty())sp="signature";
   if(!MediaURL(url)||sp.size()>32||sp.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)continue;
   std::string nparam=Parameter(url,"n"),sigOut,nOut,why;
   if((!sig.empty()||!nparam.empty())&&!m_script->Decode(sig,nparam,sigOut,nOut,why)){error=why;m_scriptCode.clear();m_store.Write("player","");return resolved>0;}
   if(!sig.empty())url=URLParameter(url,sp,sigOut);if(!nparam.empty())url=URLParameter(url,"n",nOut);
   if(MediaURL(url)){f.get<O>()["url"]=V(url);resolved++;}
  }
 }
 m_http.Trace("Locally resolved compatible stream URLs: "+Num(resolved));return resolved>0;
}
static SabrFormat SabrDescriptor(const V& f){SabrFormat d;d.itag=(unsigned)N(f,"itag");d.width=(unsigned)N(f,"width");d.height=(unsigned)N(f,"height");d.fps=(unsigned)N(f,"fps");d.bitrate=(unsigned)N(f,"bitrate");d.xtags=S(f,"xtags");SabrWire::Number(S(f,"lastModified"),d.modified);return d;}
bool Client::PrepareSabr(const std::string& id,V& player,int maxHeight,int minimumHeight,double startSeconds,StreamChoice& choice,std::string& error){
 error.clear();const V& details=Get(player,"videoDetails");if(Flag(details,"isLiveContent",false)&&N(details,"lengthSeconds")==0){error="Native SABR live playback is not supported yet.";return false;}
 const V& streaming=Get(player,"streamingData");std::string url=S(streaming,"serverAbrStreamingUrl");if(!MediaURL(url)){error="YouTube returned no valid SABR address.";return false;}
 const V& formats=Get(streaming,"adaptiveFormats");if(!formats.is<A>())return false;SabrConfig config;double audioRate=-1,videoRate=-1;int hfr=0;
 for(size_t i=0;i<formats.get<A>().size();i++){const V& f=formats.get<A>()[i];std::string mime=S(f,"mimeType");if(!S(f,"drmTrackType").empty()||Get(f,"drmFamilies").is<A>())continue;
  if(mime.find("video/mp4")==0&&mime.find("avc1")!=std::string::npos&&N(f,"height")>=minimumHeight&&N(f,"fps")>30)hfr=(std::max)(hfr,(int)N(f,"height"));
  if(!Candidate(f,maxHeight)||N(f,"itag")<1||N(f,"itag")>65535)continue;
  if(mime.find("audio/mp4")==0&&N(f,"bitrate")>0&&N(f,"bitrate")>audioRate&&(!Get(f,"audioTrack").is<O>()||Flag(Get(f,"audioTrack"),"audioIsDefault",true))){config.audio=SabrDescriptor(f);audioRate=N(f,"bitrate");}
  else if(mime.find("video/mp4")==0&&N(f,"height")>=minimumHeight&&N(f,"fps")>0&&N(f,"bitrate")>0&&N(f,"bitrate")<=12000000&&(N(f,"height")>config.video.height||(N(f,"height")==config.video.height&&N(f,"bitrate")>videoRate))){config.video=SabrDescriptor(f);videoRate=N(f,"bitrate");}
 }
 if(!config.video.itag||!config.audio.itag){error=hfr>=minimumHeight?"The requested AVC resolution is offered only above 30 fps; the current decoder target is 1080p/30.":"SABR offered no compatible AVC/stereo AAC pair at the requested resolution.";return false;}
 if((startSeconds!=startSeconds)||startSeconds<0||startSeconds>7*24*3600){error="Invalid playback start time.";return false;}
 double duration=N(details,"lengthSeconds");if(!(duration>0&&duration<=7*24*3600)){error="SABR VOD duration is unavailable or exceeds the playback limit.";return false;}config.durationMs=(SabrWire::U64)(duration*1000);
 config.startMs=(SabrWire::U64)(startSeconds*1000);if(config.startMs>=config.durationMs)config.startMs=config.durationMs>1000?config.durationMs-1000:0;
 std::string encoded=S(Get(Get(Get(player,"playerConfig"),"mediaCommonConfig"),"mediaUstreamerRequestConfig"),"videoPlaybackUstreamerConfig");
 if(!SabrWire::Base64(encoded,config.ustreamer)){error="YouTube omitted the SABR playback configuration.";return false;}
 std::string n=Parameter(url,"n");if(!n.empty()){
  std::string supplied=S(Get(player,"assets"),"js");if(supplied.compare(0,10,"/s/player/")==0)supplied="https://www.youtube.com"+supplied;
  if(!LoadPlayerCode(id,supplied,error)||!m_script->Load(m_scriptCode,error))return false;std::string sig,out;if(!m_script->Decode("",n,sig,out,error))return false;url=URLParameter(url,"n",out);
 }
 config.videoId=id;config.url=url;config.agent=m_mediaAgent;config.clientName=m_mediaAgent.find("com.google.android.youtube/")==0?3:56;config.clientVersion=config.clientName==3?"21.26.364":m_webVersion;config.osName=config.clientName==3?"Android":"";config.osVersion=config.clientName==3?"11":"";
 std::auto_ptr<SabrSession> session(new SabrSession(config));for(int n=0;n<3&&!session->Primed();n++){if(!session->Fetch(m_http)){error=session->Error();return false;}}
 if(!session->Primed()){error="SABR did not deliver initialization and media for both selected tracks.";return false;}
 delete m_sabrReady;m_sabrReady=session.release();if(++m_sabrSerial==0)++m_sabrSerial;
 std::string root="youtube360sabr://"+Num(m_sabrSerial);choice.video=root+"/video";choice.audio=root+"/audio";choice.height=config.video.height;choice.fps=config.video.fps;
 m_http.Trace("SABR primed "+Num(choice.height)+"p AVC and stereo AAC; both MP4 initializations and media received.");return true;
}
