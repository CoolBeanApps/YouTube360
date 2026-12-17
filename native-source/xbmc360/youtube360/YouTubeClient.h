// YouTube360 native client. GPL-2.0-or-later.
#ifndef YOUTUBE360_CLIENT_H
#define YOUTUBE360_CLIENT_H
#include <string>
#include <vector>
#include <map>
#include <ctime>
#include "picojson.h"
namespace YT360 {
class SabrSession;
struct Reply { int status; std::string body,error,contentType; Reply():status(0){} };
class Transport { public: virtual ~Transport(){}; virtual Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& headers)=0; virtual void Trace(const std::string&){}; virtual bool Wait(unsigned){return true;} };
class Store { public: virtual ~Store(){}; virtual std::string Read(const std::string& name)=0; virtual bool Write(const std::string& name,const std::string& bytes)=0; };
class Clock { public: virtual ~Clock(){}; virtual double Now() const=0; };
struct Segment { double start,end; std::string category; Segment():start(0),end(0){} };
struct Video { std::string id,title,channel,channelId,description,thumb; double duration,resume; Video():duration(0),resume(0){} };
struct Channel {std::string id,title,description,thumb,subscribers;};
struct Comment {std::string id,author,text,published,likes,thumb;};
class PlayerScript {
public:
 virtual ~PlayerScript(){}
 virtual bool Prepare(const std::string& source,std::string& prepared,std::string& error)=0;
 virtual bool Load(const std::string& prepared,std::string& error)=0;
 virtual bool Decode(const std::string& signature,const std::string& n,std::string& signatureOut,std::string& nOut,std::string& error)=0;
 virtual void Reset()=0;
};
std::string Escape(const std::string& value);
std::string Encode(const std::string& value);
std::string Parameter(const std::string& url,const std::string& name);
bool MediaURL(const std::string& url);
bool ImageURL(const std::string& url);
bool VideoID(const std::string& id);
bool ChannelID(const std::string& id);
bool ParseJSON(const std::string& input,picojson::value& out,std::string& error);
bool SelectStream(const picojson::value& player,std::string& url,std::string& error,int maxHeight=720);
struct StreamChoice {
 std::string video,audio;int height,fps;
 StreamChoice():height(0),fps(0){}
};
bool SelectPlayback(const picojson::value& player,StreamChoice& choice,std::string& error,
                    int maxHeight=720,bool combinedOnly=false);
bool CheckMediaReply(const Reply& reply,std::string& error);
std::string RedactMediaURLs(const std::string& text);
std::vector<Segment> ParseSegments(const picojson::value& value,bool sponsors,bool intros,bool outros,double duration);
double SkipTarget(const std::vector<Segment>& segments,double position,double lastTarget);
class SkipState {
 double m_target,m_position;
public:
 SkipState():m_target(-1),m_position(-1){}
 void Reset(){m_target=-1;m_position=-1;}
 double Update(const std::vector<Segment>& segments,double position);
};
class Client {
public:
 Client(Transport& transport,Store& store,const Clock* clock=0,PlayerScript* script=0);
 ~Client();
 bool ImportGoogleConfig(const std::string& json,std::string& error);
 SabrSession* TakeSabrSession(){SabrSession* s=m_sabrReady;m_sabrReady=0;return s;}
 bool Handle(const std::string& route,std::string& xml,std::string& error);
 bool SignedIn() const { return !m_refresh.empty()||!m_access.empty(); }
 const std::vector<Segment>& Segments() const {return m_segments;}
 bool SponsorEnabled() const {return m_sponsors;}
 const std::string& MediaAgent() const {return m_mediaAgent;}
 const std::string& SponsorStatus() const {return m_sponsorStatus;}
 const std::string& PlaybackStatus() const {return m_lastPlayback;}
private:
 SabrSession* m_sabrReady;unsigned m_sabrSerial;
 Client(const Client&);Client& operator=(const Client&);
 Transport& m_http; Store& m_store; const Clock* m_clock;PlayerScript* m_script;
 std::map<std::string,std::string> m_commentTokens;
 std::string m_sponsorStatus,m_scriptURL,m_scriptCode;double m_scriptAt;int m_signatureTimestamp;
 struct CatalogCache {double at;std::string xml;CatalogCache():at(0){}};
 std::map<std::string,CatalogCache> m_categoryCache,m_votesCache;
 std::string m_scope,m_deviceScope;double m_dislikeRetryAt;
 std::string m_client,m_secret,m_access,m_refresh,m_device,m_userCode,m_verify,m_name,m_webVersion,m_mediaAgent,m_playerID,m_lastPlayback;
 picojson::value m_playerCache;
 double m_playerAt; int m_lastStatus;
 double m_expiry,m_deviceExpiry,m_pollAt; int m_interval;
 bool m_sponsors,m_intros,m_outros;
 std::map<std::string,Video> m_videos;
 std::vector<std::string> m_history;
 std::vector<Segment> m_segments;
 double Now() const;
 void ClearLogin();
 bool SaveAccount(); bool SavePreferences(); bool SaveHistory(); bool Refresh(std::string& error);
 bool JSONRequest(const std::string& method,const std::string& url,const std::string& body,bool authenticated,picojson::value& result,std::string& error,const std::string& contentType="application/json",const std::vector<std::string>& extra=std::vector<std::string>());
 bool API(const std::string& route,picojson::value& out,std::string& error);
 bool Search(const std::string& query,std::vector<Video>& videos,std::string& error);
 bool SearchChannels(const std::string& query,std::string& xml,std::string& error);
 bool ChannelPage(const std::string& id,std::string& xml,std::string& error);
 bool Comments(const std::string& route,std::string& xml,std::string& error);
 bool Library(std::string& xml,std::string& error);
 bool Category(const std::string& category,std::string& xml,std::string& error);
 bool Votes(const std::string& id,std::string& xml,std::string& error);
 bool AccountAction(const std::string& route,std::string& xml,std::string& error);
 bool CanManage() const;
 bool Subscription(const std::string& route,std::string& xml,std::string& error);
 bool LookupSubscription(const std::string& channel,std::string& subscription,std::string& error);
 bool ResolveStreams(const std::string& id,picojson::value& player,int maxHeight,std::string& error);
 bool LoadPlayerCode(const std::string& id,const std::string& supplied,std::string& error);
 bool Suggest(const std::string& id,std::vector<Video>& videos,std::string& error);
 bool Popular(std::vector<Video>& videos,std::string& error);
 bool Player(const std::string& id,picojson::value& result,std::string& error,int profile=0);
 bool Prepare(const std::string& id,int maxHeight,std::string& xml,std::string& error,
              int minimumHeight=0,bool preferHD=false,double startSeconds=0,bool combinedOnly=false);
 bool PrepareSabr(const std::string& id,picojson::value& player,int maxHeight,int minimumHeight,double startSeconds,StreamChoice& choice,std::string& error);
 bool Diagnostics(std::string& xml,std::string& error);
 bool Detail(const std::string& id,Video& video,picojson::value* player,std::string& error);
 bool Login(const std::string& route,std::string& xml,std::string& error);
 std::string Directory(const std::vector<Video>& videos,const std::string& title);
 std::string Item(const Video& video,const std::string& element="item");
 void Remember(const Video& video); void Collect(const picojson::value& data,std::vector<Video>& out,unsigned depth);
};
}
#endif
