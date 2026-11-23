#include "TestSupport.h"
struct UpgradeHTTP:Fake {
 int rydStatus,writeStatus;std::string ryd,playlists,embed,js;bool failWrite;
 UpgradeHTTP():rydStatus(200),writeStatus(204),failWrite(false){
  ryd="{\"id\":\"jNQXAC9IVRw\",\"likes\":12400,\"dislikes\":314,\"deleted\":false}";
  playlists="{\"items\":[{\"id\":\"PLown\",\"snippet\":{\"title\":\"My & playlist\"}}],\"nextPageToken\":\"next-page\"}";
  embed="<script>ytcfg.set({\"INNERTUBE_CLIENT_VERSION\":\"2.20261023.01.00\"});</script><script src=\"/s/player/current/player_embed_es6.vflset/en_US/base.js\"></script>";js="var config={signatureTimestamp:20746};";
 }
 Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& heads){
  std::string text;int status=200;bool own=true;
  if(url.find("returnyoutubedislikeapi.com/")!=std::string::npos){status=rydStatus;text=ryd;}
  else if(url.find("/videos/rate?")!=std::string::npos){status=failWrite?403:writeStatus;text=failWrite?"{\"error\":{\"message\":\"Denied\"}}":"";}
  else if(url.find("/videos/getRating?")!=std::string::npos)text="{\"items\":[{\"videoId\":\"jNQXAC9IVRw\",\"rating\":\"dislike\"}]}";
  else if(url.find("/videos?part=statistics")!=std::string::npos)text="{\"items\":[{\"statistics\":{\"likeCount\":\"20000\"}}]}";
  else if(url.find("/playlists?")!=std::string::npos)text=playlists;
  else if(url.find("/playlistItems?")!=std::string::npos&&method=="POST")text="{\"id\":\"inserted-item\"}";
  else if(url.find("/embed/")!=std::string::npos)text=embed;
  else if(url.find("/s/player/")!=std::string::npos)text=js;
  else own=false;
  if(!own)return Fake::Send(method,url,body,heads);Request q;q.method=method;q.url=url;q.body=body;q.heads=heads;requests.push_back(q);Reply r;r.status=status;r.body=text;return r;
 }
};
struct ScriptStub:PlayerScript {
 bool Prepare(const std::string& s,std::string& p,std::string&){p=s;return true;}bool Load(const std::string&,std::string&){return true;}
 bool Decode(const std::string& s,const std::string& n,std::string& so,std::string& no,std::string&){so=s;no=n;return true;}void Reset(){}
};
int main(){
 UpgradeHTTP http;Memory store;TestClock clock;Client client(http,store,&clock);std::string xml,e;
 Check(client.Handle("/v1/home.xml?category=music",xml,e)&&xml.find("category=\"music\"")!=std::string::npos,"category opens a shelf document");
 Check(xml.find("Popular music")!=std::string::npos&&xml.find("Music videos")!=std::string::npos&&xml.find("Live performances")!=std::string::npos&&xml.find("New releases")!=std::string::npos,"music has four separately named rows");
 Check(http.requests.size()==4&&http.requests[1].url.find("official%20music%20videos")!=std::string::npos,"category queries distinct topics rather than one keyword result list");
 size_t before=http.requests.size();Check(client.Handle("/v1/home.xml?category=music",xml,e)&&http.requests.size()==before,"reuse category shelves within cache lifetime");
 Check(!client.Handle("/v1/home.xml?category=invalid",xml,e)&&http.requests.size()==before,"reject unknown categories without networking");
 clock.now+=601;Check(client.Handle("/v1/home.xml?category=music",xml,e)&&http.requests.size()==before+4,"refresh expired category shelves");
 Check(client.Handle("/v1/votes.xml?id=jNQXAC9IVRw",xml,e)&&xml.find("<likes>12.4K</likes>")!=std::string::npos&&xml.find("<dislikes>314</dislikes>")!=std::string::npos,"format real service counts for icon buttons");
 Request vote=http.requests.back();bool leak=false;for(size_t n=0;n<vote.heads.size();n++)if(vote.heads[n].find("Authorization:")==0)leak=true;Check(!leak,"never send an account token to the dislike provider");
 before=http.requests.size();Check(client.Handle("/v1/votes.xml?id=jNQXAC9IVRw",xml,e)&&http.requests.size()==before,"cache public counts to respect service limits");
 Check(!client.Handle("/v1/rating?id=jNQXAC9IVRw&rating=like",xml,e)&&http.requests.size()==before,"signed-out rating never creates a remote write");
 Memory reader;reader.data["google"]="{\"client_id\":\"own-app\"}";reader.data["account"]="{\"access_token\":\"own-private-token\",\"expires_at\":20000000000,\"scope\":\"https://www.googleapis.com/auth/youtube.readonly\"}";Client readonly(http,reader,&clock);
 Check(!readonly.Handle("/v1/rating?id=jNQXAC9IVRw&rating=like",xml,e)&&e.find("Reconnect")!=std::string::npos&&http.requests.size()==before,"read-only accounts must grant action access before writes");
 UpgradeHTTP rateHTTP;rateHTTP.rydStatus=429;Memory rateStore;Client limited(rateHTTP,rateStore,&clock);
 Check(limited.Handle("/v1/votes.xml?id=jNQXAC9IVRw",xml,e)&&xml.find("<dislikes></dislikes>")!=std::string::npos,"unavailable estimates stay unknown instead of displaying zero");
 before=rateHTTP.requests.size();Check(limited.Handle("/v1/votes.xml?id=aqz-KE-bpKQ",xml,e)&&rateHTTP.requests.size()==before,"back off across different videos after service rate limiting");
 Memory writer;writer.data["google"]=reader.data["google"];writer.data["account"]="{\"access_token\":\"own-private-token\",\"expires_at\":20000000000,\"scope\":\"https://www.googleapis.com/auth/youtube\"}";UpgradeHTTP writes;Client account(writes,writer,&clock);
 Check(account.Handle("/v1/rating?id=jNQXAC9IVRw&rating=like",xml,e)&&xml.find("<ok>true</ok>")!=std::string::npos,"accept Google's successful 204 rating response");
 Check(writes.requests.back().method=="POST"&&writes.requests.back().body.empty()&&writes.requests.back().url.find("rating=like")!=std::string::npos,"send the documented rating request without a body");
 bool bearer=false;for(size_t n=0;n<writes.requests.back().heads.size();n++)if(writes.requests.back().heads[n]=="Authorization: Bearer own-private-token")bearer=true;Check(bearer,"authorize writes only to Google");
 before=writes.requests.size();Check(!account.Handle("/v1/rating?id=jNQXAC9IVRw&rating=arbitrary",xml,e)&&writes.requests.size()==before,"invalid ratings cannot trigger network writes");
 Check(account.Handle("/v1/rating?id=jNQXAC9IVRw&rating=none",xml,e)&&writes.requests.back().url.find("rating=none")!=std::string::npos,"allow viewers to remove an existing rating");
 Check(account.Handle("/v1/playlists.xml?id=jNQXAC9IVRw",xml,e)&&xml.find("My &amp; playlist")!=std::string::npos&&xml.find("next-page")!=std::string::npos,"list actual owned playlists with paging");
 Check(account.Handle("/v1/playlists.xml?id=jNQXAC9IVRw&page=next-page",xml,e)&&writes.requests.back().url.find("pageToken=next-page")!=std::string::npos,"load another owned playlist page");
 Check(account.Handle("/v1/save?id=jNQXAC9IVRw&playlist=PLown",xml,e)&&xml.find("<saved>true</saved>")!=std::string::npos,"save only after a playlist is selected");
 V inserted;Check(ParseJSON(writes.requests.back().body,inserted,e)&&inserted.get<picojson::object>()["snippet"].get<picojson::object>()["playlistId"].get<std::string>()=="PLown","playlist insert targets the selected playlist");
 before=writes.requests.size();Check(!account.Handle("/v1/save?id=jNQXAC9IVRw&playlist=bad%2Fid",xml,e)&&writes.requests.size()==before,"reject malformed playlist destinations before a write");
 writes.failWrite=true;Check(!account.Handle("/v1/rating?id=jNQXAC9IVRw&rating=dislike",xml,e)&&xml.empty()&&e.find("403")!=std::string::npos,"remote rejection is not presented as a saved rating");
 Check(account.Handle("/v1/votes.xml?id=jNQXAC9IVRw",xml,e)&&xml.find("<likes>20K</likes>")!=std::string::npos&&xml.find("<rating>dislike</rating>")!=std::string::npos,"prefer YouTube likes and the account's actual rating");
 leak=false;for(size_t i=0;i<writes.requests.size();i++)if(writes.requests[i].url.find("returnyoutubedislikeapi.com")!=std::string::npos)for(size_t j=0;j<writes.requests[i].heads.size();j++)if(writes.requests[i].heads[j].find("Authorization:")==0)leak=true;Check(!leak,"signed-in count fetching still protects the bearer token");
 Memory oauth;oauth.data["google"]=reader.data["google"];UpgradeHTTP auth;Client login(auth,oauth,&clock);
 Check(login.Handle("/v1/auth/start?manage=1",xml,e)&&auth.requests.back().body.find("youtube.readonly")==std::string::npos&&auth.requests.back().body.find("scope=https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fyoutube")!=std::string::npos,"request a device-flow-supported scope for ratings and playlists");
 clock.now+=5;auth.token="{\"access_token\":\"new-token\",\"refresh_token\":\"new-refresh\",\"expires_in\":3600,\"scope\":\"https://www.googleapis.com/auth/youtube.readonly\"}";
 Check(login.Handle("/v1/auth/poll",xml,e),"complete a partial grant");before=auth.requests.size();Check(!login.Handle("/v1/rating?id=jNQXAC9IVRw&rating=like",xml,e)&&auth.requests.size()==before,"honor the scope actually granted by Google");
 // Lower progressive playback must not prevent negotiating an offered HD pair.
 UpgradeHTTP hd;Memory hs;ScriptStub script;Client high(hd,hs,&clock,&script);
 hd.playerFallback="{\"playabilityStatus\":{\"status\":\"OK\"},\"streamingData\":{\"adaptiveFormats\":[{\"height\":1080,\"width\":1920,\"fps\":30,\"bitrate\":3000000,\"mimeType\":\"video/mp4; codecs=avc1.640028\",\"url\":\"https://r1.googlevideo.com/hd\"},{\"bitrate\":128000,\"audioChannels\":2,\"mimeType\":\"audio/mp4; codecs=mp4a.40.2\",\"url\":\"https://r1.googlevideo.com/audio\"}]}}";
 Check(high.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=1080p",xml,e)&&xml.find("<height>1080</height>")!=std::string::npos,"try the alternate HD response before accepting 360p");
 bool stamp=false,es5=false;for(size_t n=0;n<hd.requests.size();n++){if(hd.requests[n].body.find("WEB_EMBEDDED_PLAYER")!=std::string::npos)stamp=hd.requests[n].body.find("signatureTimestamp")!=std::string::npos&&hd.requests[n].body.find("20746")!=std::string::npos;if(hd.requests[n].url.find("/s/player/")!=std::string::npos)es5=hd.requests[n].url.find("_es6.")==std::string::npos;}
 Check(stamp,"include the matching player signature timestamp in HD negotiation");Check(es5,"request the public ES5 script variant for the console interpreter");
 UpgradeHTTP low;Memory ls;Client noHD(low,ls,&clock);
 Check(!noHD.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=1080p",xml,e)&&xml.empty()&&e.find("highest verified compatible stream was 360p")!=std::string::npos,"explicit 1080p cannot silently succeed at 360p");
 Check(noHD.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=original",xml,e)&&xml.find("<height>360</height>")!=std::string::npos&&xml.find("Best available: 360p")!=std::string::npos,"Best available can use an honestly identified lower resolution");
 V sabr;Check(ParseJSON(low.player,sabr,e),"parse SABR regression fixture");picojson::object& delivery=sabr.get<picojson::object>()["streamingData"].get<picojson::object>();delivery["serverAbrStreamingUrl"]=V("https://r1.googlevideo.com/sabr");
 V advertised;ParseJSON("{\"height\":1080,\"fps\":30,\"mimeType\":\"video/mp4; codecs=avc1.640028\"}",advertised,e);picojson::array advertisedRows;advertisedRows.push_back(advertised);delivery["adaptiveFormats"]=V(advertisedRows);low.player=sabr.serialize();Memory sabrStore;Client sabrClient(low,sabrStore,&clock);
 Check(!sabrClient.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=1080p",xml,e)&&e.find("SABR offered no compatible")!=std::string::npos,"advertised HD still needs a complete compatible SABR pair");
 std::cout<<count<<" category, account actions, counts and HD negotiation checks passed\n";
}
