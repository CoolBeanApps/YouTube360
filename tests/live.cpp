#include "YouTubeClient.h"
#include <curl/curl.h>
#include <iostream>
struct Empty:YT360::Store{std::string Read(const std::string&){return "";}bool Write(const std::string&,const std::string&){return true;}};
struct Buffer {std::string body;size_t limit;bool truncated;Buffer():limit(4194304),truncated(false){}};
size_t receive(char* s,size_t a,size_t b,void* p){Buffer* out=(Buffer*)p;if(a&&b>4194304/a)return 0;size_t n=a*b,room=out->limit-out->body.size();if(n>room){out->body.append(s,room);out->truncated=true;return 0;}out->body.append(s,n);return n;}
struct HTTP:YT360::Transport{
 void Trace(const std::string& line){std::cout<<line<<"\n"<<std::flush;}
 YT360::Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& h){
  YT360::Reply r;Buffer buffer;bool probe=false;CURL* c=curl_easy_init();curl_slist* heads=0;
  for(size_t i=0;i<h.size();i++){heads=curl_slist_append(heads,h[i].c_str());if(h[i]=="Range: bytes=0-1023"&&YT360::MediaURL(url))probe=true;}
  if(probe)buffer.limit=1024;
  curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_HTTPHEADER,heads);curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,&buffer);
  curl_easy_setopt(c,CURLOPT_TIMEOUT,25L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,8L);curl_easy_setopt(c,CURLOPT_USERAGENT,"YouTube360/0.3.0 (native client test)");
  if(method=="POST"){curl_easy_setopt(c,CURLOPT_POST,1L);curl_easy_setopt(c,CURLOPT_POSTFIELDS,body.c_str());curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE,(long)body.size());}
  CURLcode code=curl_easy_perform(c);long status=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);r.status=(int)status;
  char* type=0;curl_easy_getinfo(c,CURLINFO_CONTENT_TYPE,&type);if(type)r.contentType=type;
  r.body.swap(buffer.body);if(code!=CURLE_OK&&!(probe&&buffer.truncated&&code==CURLE_WRITE_ERROR))r.error=curl_easy_strerror(code);
  if(url.find("youtubei/v1/player")!=std::string::npos&&r.status==200){
   picojson::value player;std::string why;YT360::StreamChoice selected;
   if(YT360::ParseJSON(r.body,player,why)){
    if(YT360::SelectPlayback(player,selected,why,1080))std::cout<<"Live selected candidate: "<<selected.height<<"p, "<<(selected.audio.empty()?"combined MP4":"separate AVC/AAC pair")<<" (not yet probed/decoded)\n"<<std::flush;
    if(player.is<picojson::object>()){
     picojson::value data=player.get<picojson::object>()["streamingData"];
     if(data.is<picojson::object>()){
      picojson::value formats=data.get<picojson::object>()["adaptiveFormats"];
      if(formats.is<picojson::array>())for(size_t n=0;n<formats.get<picojson::array>().size();n++){
       picojson::value f=formats.get<picojson::array>()[n];if(!f.is<picojson::object>())continue;picojson::object& row=f.get<picojson::object>();
       std::cout<<"Offered adaptive: height="<<row["height"].serialize()<<" fps="<<row["fps"].serialize()<<" bitrate="<<row["bitrate"].serialize()<<" mime="<<row["mimeType"].serialize()<<" direct="<<row["url"].is<std::string>()<<"\n";
      }
     }
    }
   }
  }
  curl_slist_free_all(heads);curl_easy_cleanup(c);return r;
 }
};
int main(){
 curl_global_init(CURL_GLOBAL_DEFAULT);HTTP http;Empty store;YT360::Client client(http,store);std::string xml,error;
 bool browse=client.Handle("/v1/list.xml?path="+YT360::Encode("jellyfin://search/big buck bunny/"),xml,error);
 std::cout<<"Guest search: "<<(browse?"returned metadata":error)<<" ("<<xml.size()<<" bytes)\n"<<std::flush;
 bool suggestions=client.Handle("/v1/list.xml?path="+YT360::Encode("jellyfin://suggestions/jNQXAC9IVRw/"),xml,error);
 std::cout<<"Guest suggestions: "<<(suggestions?"returned metadata":error)<<" ("<<xml.size()<<" bytes)\n"<<std::flush;
 bool play=client.Handle("/v1/prepare.xml?id=M7lc1UVf-VE&quality=1080p",xml,error);
 std::cout<<"1080p-cap playback preparation: "<<(play?"MP4 header verified, not decoded":error)<<"\n";
 std::cout<<"No Google account was used. Google login, console decoding, seeking, and SponsorBlock skipping remain unverified.\n";return 0;
}
