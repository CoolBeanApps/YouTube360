#ifndef YT360_TEST_SUPPORT_H
#define YT360_TEST_SUPPORT_H
#include "YouTubeClient.h"
#include "TVSearch.h"
#include "TVKeyboard.h"
#include <iostream>
#include <sstream>
#include <cstdlib>
#include <vector>
#include <map>
using namespace YT360;
typedef picojson::value V;
int count=0;
void Check(bool ok,const char* message){count++;if(!ok){std::cerr<<"FAILED: "<<message<<"\n";std::exit(1);}}
struct Memory:Store{std::map<std::string,std::string> data;bool fail;Memory():fail(false){}std::string Read(const std::string& k){return data[k];}bool Write(const std::string& k,const std::string& v){if(fail)return false;data[k]=v;return true;}};
struct Request{std::string method,url,body;std::vector<std::string> heads;};
struct TestClock:Clock{double now;TestClock():now(1800000000){}double Now() const{return now;}};
struct Fake:Transport{
 std::vector<Request> requests;std::vector<std::string> traces;std::string search,watch,player,playerFallback,device,token,probeRejectMatch;int sponsorStatus,probeStatus,tokenStatus,apiRejects;bool networkError,probeHTML;
 Fake():sponsorStatus(200),probeStatus(206),tokenStatus(200),apiRejects(0),networkError(false),probeHTML(false){
  search="{\"contents\":[{\"videoRenderer\":{\"videoId\":\"jNQXAC9IVRw\",\"title\":{\"runs\":[{\"text\":\"A & B\"}]},\"ownerText\":{\"simpleText\":\"Channel\"}}}]}";
  watch="{\"contents\":[]}";
  player="{\"playabilityStatus\":{\"status\":\"OK\"},\"videoDetails\":{\"videoId\":\"jNQXAC9IVRw\",\"title\":\"A & B\",\"author\":\"Channel\",\"lengthSeconds\":\"100\"},\"streamingData\":{\"formats\":[{\"height\":360,\"mimeType\":\"video/mp4; codecs=\\\"avc1.42001E, mp4a.40.2\\\"\",\"url\":\"https://r1.googlevideo.com/videoplayback?test=1\"}]}}";
  device="{\"device_code\":\"private-device-code\",\"user_code\":\"ABCD-EFGH\",\"verification_url\":\"https://www.google.com/device\",\"expires_in\":1800,\"interval\":5}";
  token="{\"access_token\":\"refreshed-private-token\",\"expires_in\":3600}";
 }
 void Trace(const std::string& line){traces.push_back(line);}
 Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& headers){Request q;q.method=method;q.url=url;q.body=body;q.heads=headers;requests.push_back(q);Reply r;r.status=200;if(networkError){r.error="network failed";return r;}
  if(url.find("/results?")!=std::string::npos)r.body="<script>var ytInitialData = "+search+";</script>";
  else if(url.find("/watch?v=")!=std::string::npos)r.body="<script>var ytInitialData = "+watch+";</script>";
  else if(url.find("https://www.youtube.com/embed/")==0)r.body="<script>ytcfg.set({\"INNERTUBE_CLIENT_VERSION\":\"2.20260708.00.00\"});</script>";
  else if(url.find("youtubei/v1/player")!=std::string::npos)r.body=body.find("WEB_EMBEDDED_PLAYER")!=std::string::npos&&!playerFallback.empty()?playerFallback:player;
  else if(MediaURL(url)){r.status=!probeRejectMatch.empty()&&url.find(probeRejectMatch)!=std::string::npos?403:probeStatus;r.contentType=probeHTML?"text/html":"video/mp4";r.body=probeHTML?"<html>Site Unavailable</html>":std::string(4,'\0')+"ftypisom";}
  else if(url.find("sponsor.ajay.app")!=std::string::npos){r.status=sponsorStatus;r.body=sponsorStatus==200?"[{\"category\":\"sponsor\",\"segment\":[10,20]}]":"{}";}
  else if(url.find("/device/code")!=std::string::npos)r.body=device;
  else if(url.find("/token")!=std::string::npos){r.status=tokenStatus;r.body=token;}
  else if(url.find("www.googleapis.com/youtube/v3/")!=std::string::npos&&apiRejects>0){apiRejects--;r.status=401;r.body="{\"error\":{\"message\":\"Expired token\"}}";}
  else r.body="{\"items\":[]}";
  return r;
 }
};

#endif
