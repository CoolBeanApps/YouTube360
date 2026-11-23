#include "TestSupport.h"
#include "SponsorMonitor.h"

struct FeaturesHTTP:Fake {
 std::string channel,next,embed,script,accountRows;int nextStatus;
 FeaturesHTTP():nextStatus(200){}
 Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& heads){
  std::string result;int status=200;bool own=true;
  if(url.find("/channel/UC")!=std::string::npos)result="<script>var ytInitialData = "+channel+";</script>";
  else if(url.find("youtubei/v1/next")!=std::string::npos){result=next;status=nextStatus;}
  else if(url.find("/embed/")!=std::string::npos&&!embed.empty())result=embed;
  else if(url.find("/s/player/")!=std::string::npos)result=script;
  else if(url.find("www.googleapis.com/youtube/v3/")!=std::string::npos&&!accountRows.empty())result=accountRows;
  else own=false;
  if(!own)return Fake::Send(method,url,body,heads);
  Request q;q.method=method;q.url=url;q.body=body;q.heads=heads;requests.push_back(q);Reply r;r.status=status;r.body=result;return r;
 }
};
struct Decoder:PlayerScript {
 int prepared,loaded,decoded,reset;bool fail;
 Decoder():prepared(0),loaded(0),decoded(0),reset(0),fail(false){}
 bool Prepare(const std::string& source,std::string& output,std::string& e){prepared++;output=source;return true;}
 bool Load(const std::string&,std::string&){loaded++;return true;}
 bool Decode(const std::string& s,const std::string& n,std::string& so,std::string& no,std::string& e){decoded++;if(fail){e="transform rejected";return false;}so=s.empty()?"":"decoded-signature";no=n.empty()?"":"decoded-n";return true;}
 void Reset(){reset++;}
};
int main(){
 std::string xml,e;const std::string channelId="UCabcdefghijklmnopqrstuv";
 Check(ChannelID(channelId)&&!ChannelID("UCbad")&&!ChannelID("../UCabcdefghijklmnopqrs"),"validate public channel addresses");
 FeaturesHTTP http;Memory store;Client client(http,store);
 http.search="{\"contents\":[{\"channelRenderer\":{\"channelId\":\""+channelId+"\",\"title\":{\"simpleText\":\"A & B\"},\"thumbnail\":{\"thumbnails\":[{\"url\":\"//yt3.ggpht.com/avatar\"}]}}},{\"channelRenderer\":{\"channelId\":\""+channelId+"\",\"title\":{\"simpleText\":\"Duplicate\"}}},{\"adSlotRenderer\":{},\"channelRenderer\":{\"channelId\":\"UCzzzzzzzzzzzzzzzzzzzzzz\",\"title\":{\"simpleText\":\"Advert\"}}}]}";
 Check(client.Handle("/v1/list.xml?path="+Encode("jellyfin://channelsearch/two%20words/"),xml,e),"guest channel search route");
 Check(http.requests.back().url.find("search_query=two%20words&sp=EgIQAg%3D%3D")!=std::string::npos,"send channel filter with preserved words");
 Check(xml.find("A &amp; B")!=std::string::npos&&xml.find("https://yt3.ggpht.com/avatar")!=std::string::npos,"channel labels and protocol-relative avatar");
 Check(xml.find("Duplicate")==std::string::npos&&xml.find("Advert")==std::string::npos,"remove duplicate and promoted channels");
 Check(xml.find("jellyfin://channel/"+channelId+"/")!=std::string::npos,"channel results open public channel page");
 http.channel="{\"metadata\":{\"channelMetadataRenderer\":{\"title\":\"Channel title\",\"description\":\"About & details\",\"avatar\":{\"thumbnails\":[{\"url\":\"//yt3.ggpht.com/profile\"}]}}},\"contents\":{\"twoColumnBrowseResultsRenderer\":{\"tabs\":[{\"tabRenderer\":{\"content\":{\"videoRenderer\":{\"videoId\":\"aqz-KE-bpKQ\",\"title\":{\"simpleText\":\"Wrong tab\"}}}}},{\"tabRenderer\":{\"selected\":true,\"content\":{\"videoRenderer\":{\"videoId\":\"jNQXAC9IVRw\",\"title\":{\"simpleText\":\"Uploads\"}}}}}]}}}";
 Check(client.Handle("/v1/list.xml?path="+Encode("jellyfin://channel/"+channelId+"/"),xml,e),"open public channel without account");
 Check(xml.find("avatar=\"https://yt3.ggpht.com/profile\"")!=std::string::npos&&xml.find("About &amp; details")!=std::string::npos,"channel header has avatar and escaped description");
 Check(xml.find("Uploads")!=std::string::npos&&xml.find("Wrong tab")==std::string::npos,"channel videos use selected uploads tab");
 size_t before=http.requests.size();Check(!client.Handle("/v1/list.xml?path="+Encode("jellyfin://channel/invalid/"),xml,e)&&http.requests.size()==before,"invalid channel never makes a request");
 http.watch="{\"contents\":[{\"itemSectionRenderer\":{\"sectionIdentifier\":\"comment-item-section\",\"contents\":[{\"continuationItemRenderer\":{\"continuationEndpoint\":{\"continuationCommand\":{\"token\":\"first-page\"}}}}]}}]}";
 http.next="{\"onResponseReceivedEndpoints\":[{\"appendContinuationItemsAction\":{\"targetId\":\"comments-section\",\"continuationItems\":[{\"commentThreadRenderer\":{\"comment\":{\"commentRenderer\":{\"commentId\":\"c1\",\"authorText\":{\"simpleText\":\"User\"},\"contentText\":{\"runs\":[{\"text\":\"Hello & welcome\"}]},\"voteCount\":{\"simpleText\":\"7\"}}},\"replies\":{\"commentRepliesRenderer\":{\"contents\":[{\"continuationItemRenderer\":{\"continuationEndpoint\":{\"continuationCommand\":{\"token\":\"reply-token\"}}}}]}}}},{\"continuationItemRenderer\":{\"continuationEndpoint\":{\"continuationCommand\":{\"token\":\"second-page\"}}}}]}}]}";
 Check(client.Handle("/v1/comments.xml?id=jNQXAC9IVRw",xml,e),"load public comments continuation");
 Check(http.requests.back().body.find("first-page")!=std::string::npos&&xml.find("Hello &amp; welcome")!=std::string::npos&&xml.find("more=\"true\"")!=std::string::npos,"comments preserve text and pagination");
 http.next="{\"frameworkUpdates\":{\"entityBatchUpdate\":{\"mutations\":[{\"payload\":{\"commentEntityPayload\":{\"properties\":{\"commentId\":\"c2\",\"content\":{\"content\":\"Modern comment\"},\"publishedTime\":\"1 day ago\"},\"author\":{\"displayName\":\"Modern user\"},\"toolbar\":{\"likeCountNotliked\":\"9\"}}}}]}}}";
 Check(client.Handle("/v1/comments.xml?id=jNQXAC9IVRw&more=1",xml,e),"load next comment page");
 Check(http.requests.back().body.find("second-page")!=std::string::npos&&http.requests.back().body.find("reply-token")==std::string::npos,"never use reply continuation as next page");
 Check(xml.find("Modern comment")!=std::string::npos&&xml.find("Modern user")!=std::string::npos&&xml.find("more=\"false\"")!=std::string::npos,"read modern comment payload and exhausted state");
 before=http.requests.size();Check(client.Handle("/v1/comments.xml?id=jNQXAC9IVRw&more=1",xml,e)&&http.requests.size()==before&&xml.find("No more comments")!=std::string::npos,"exhausted comments do not repeat requests");
 http.watch="{\"contents\":[]}";Check(client.Handle("/v1/comments.xml?id=aqz-KE-bpKQ",xml,e)&&xml.find("disabled or unavailable")!=std::string::npos,"disabled comments give a visible explanation");
 Check(client.Handle("/v1/event?session=jNQXAC9IVRw&seconds=20",xml,e),"record actual history");
 before=http.requests.size();Check(client.Handle("/v1/library.xml",xml,e)&&http.requests.size()==before,"signed-out library reads local history without account API calls");
 Check(xml.find("<section id=\"history\">")!=std::string::npos&&xml.find("i.ytimg.com/vi/jNQXAC9IVRw")!=std::string::npos&&xml.find("Sign in to view your Playlists")!=std::string::npos,"library contains real history thumbnails and account notices");
 Memory account;account.data["google"]="{\"client_id\":\"own-app\"}";account.data["account"]="{\"access_token\":\"private-test-token\",\"expires_at\":20000000000}";
 FeaturesHTTP accountHttp;accountHttp.accountRows="{\"items\":[{\"id\":\"PLtest\",\"snippet\":{\"title\":\"Real playlist\",\"thumbnails\":{\"high\":{\"url\":\"https://i.ytimg.com/vi/jNQXAC9IVRw/hqdefault.jpg\"}},\"resourceId\":{\"channelId\":\""+channelId+"\"}},\"contentDetails\":{\"relatedPlaylists\":{\"likes\":\"LLtest\"},\"videoId\":\"jNQXAC9IVRw\"}}]}";
 Client accountClient(accountHttp,account);Check(accountClient.Handle("/v1/library.xml",xml,e)&&xml.find("Real playlist")!=std::string::npos&&xml.find("hqdefault.jpg")!=std::string::npos,"account library shelves retain API thumbnails");
 // Resolution selection must no longer force a combined 360p stream at 720p.
 V player;Check(ParseJSON(http.player,player,e),"load combined stream fixture");
 V video,audio;ParseJSON("{\"height\":720,\"width\":1280,\"fps\":30,\"bitrate\":2000000,\"mimeType\":\"video/mp4; codecs=avc1.64001F\",\"url\":\"https://r1.googlevideo.com/video?n=old\"}",video,e);
 ParseJSON("{\"bitrate\":128000,\"audioChannels\":2,\"mimeType\":\"audio/mp4; codecs=mp4a.40.2\",\"signatureCipher\":\"url=https%3A%2F%2Fr1.googlevideo.com%2Faudio%3Fn%3Dold&sp=sig&s=encrypted\"}",audio,e);
 picojson::array streams;streams.push_back(video);streams.push_back(audio);player.get<picojson::object>()["streamingData"].get<picojson::object>()["adaptiveFormats"]=V(streams);
 FeaturesHTTP playback;playback.player=player.serialize();playback.embed="<link href='/s/player/test/player.css'><script src=\"/s/player/test/player_embed.vflset/en_US/base.js\"></script>";playback.script="synthetic player source";
 Memory playbackStore;TestClock clock;Decoder decoder;Client decoded(playback,playbackStore,&clock,&decoder);
 Check(decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=720p",xml,e),"resolve adaptive formats at 720p");
 Check(xml.find("<height>720</height>")!=std::string::npos&&xml.find("decoded-signature")!=std::string::npos&&xml.find("decoded-n")!=std::string::npos,"720p opens transformed video and AAC instead of 360p");
 Check(decoder.prepared==1&&decoder.loaded==1&&decoder.decoded==2&&decoder.reset==1,"prepare decoder once and release its heap before playback");
 V cache;Check(ParseJSON(playbackStore.data["player"],cache,e)&&cache.get<picojson::object>()["url"].get<std::string>().find("player_embed.vflset/en_US/base.js")!=std::string::npos,"skip player CSS while locating JavaScript");
 Check(decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=720p",xml,e)&&decoder.prepared==1,"reuse prepared player cache");
 Decoder cachedDecoder;Client cachedClient(playback,playbackStore,&clock,&cachedDecoder);Check(cachedClient.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=720p",xml,e)&&cachedDecoder.prepared==0&&cachedDecoder.loaded==1,"load saved decoder cache across client restarts");
 picojson::object assets;assets["js"]=V("/s/player/updated/player_ias.vflset/en_US/base.js");player.get<picojson::object>()["assets"]=V(assets);playback.player=player.serialize();
 Decoder updatedDecoder;Client updatedClient(playback,playbackStore,&clock,&updatedDecoder);before=playback.requests.size();Check(updatedClient.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=720p",xml,e)&&updatedDecoder.prepared==1,"player asset version invalidates older cached script");
 bool embedRequested=false;for(size_t n=before;n<playback.requests.size();n++)if(playback.requests[n].url.find("/embed/")!=std::string::npos)embedRequested=true;Check(!embedRequested,"use supplied valid script address without another embed request");
 playback.probeRejectMatch="/audio";Check(decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=original",xml,e)&&xml.find("<height>360</height>")!=std::string::npos&&xml.find("<audio></audio>")!=std::string::npos,"failed AAC falls back to known combined stream");
 playback.sponsorStatus=404;Check(decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw",xml,e)&&decoded.SponsorStatus()=="On, no matching segments","SponsorBlock 404 is an enabled empty lookup");
 playback.sponsorStatus=503;Check(decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw",xml,e)&&decoded.SponsorStatus().find("Lookup failed:")==0,"SponsorBlock failure is visible without blocking playback");
 Check(decoded.Handle("/v1/preferences?sponsor=0&intro=0&outro=0",xml,e)&&decoded.Handle("/v1/prepare.xml?id=jNQXAC9IVRw",xml,e)&&decoded.SponsorStatus()=="Off","SponsorBlock disabled status is truthful");
 SponsorMonitor monitor;monitor.Request(10,20,100);Check(!monitor.Observe(10.2,300)&&monitor.observed==0,"requested skip is not counted as completed");
 Check(monitor.Observe(20.1,400)&&monitor.observed==1&&monitor.requested==1,"actual playback jump confirms a skip");
 monitor.Request(10,20,1000);Check(!monitor.Observe(15,6001)&&monitor.timedOut==1,"failed seek times out visibly");
 monitor.Request(19.8,20,10000);Check(!monitor.Observe(20,10200),"natural progress across target is not a successful skip");
 monitor.Reset();monitor.Request(10,20,0xfffffff0u);Check(monitor.Observe(20,84)&&monitor.observed==1,"seek monitor survives tick wrap");
 std::cout<<count<<" catalog, adaptive playback and SponsorBlock checks passed\n";
}
