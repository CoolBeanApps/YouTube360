#include "TestSupport.h"
#include "Sabr.h"
#include <fstream>
#include <iterator>
static std::string Load(const std::string& path){std::ifstream f(path.c_str(),std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());}
static void Save(const std::string& path,const std::string& bytes){std::ofstream f(path.c_str(),std::ios::binary);f.write(bytes.data(),bytes.size());}
static SabrConfig Config(){SabrConfig c;c.url="https://r1.googlevideo.com/videoplayback?sabr=1&rn=99";c.ustreamer="\1\2\3\4";c.videoId="jNQXAC9IVRw";c.durationMs=6000;c.clientVersion="21.26.364";c.agent="native-test";c.video.itag=137;c.video.width=1920;c.video.height=1080;c.video.fps=30;c.video.bitrate=4000000;c.audio.itag=140;c.audio.bitrate=128000;return c;}
struct SabrHTTP:Fake {
 std::vector<std::string> responses;unsigned index,waited;int status;std::string type;bool waitOk;
 SabrHTTP():index(0),waited(0),status(200),type("application/vnd.yt-ump"),waitOk(true){}
 bool Wait(unsigned n){waited+=n;return waitOk;}
 Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& headers){
  if(!MediaURL(url)||method!="POST")return Fake::Send(method,url,body,headers);
  Request q;q.method=method;q.url=url;q.body=body;q.heads=headers;requests.push_back(q);Reply r;r.status=status;r.contentType=type;if(index<responses.size())r.body=responses[index++];return r;
 }
};
static void Drain(SabrSession& s,int side,std::string& out){char b[32761];while(s.Available(side)){int n=s.Read(side,b,sizeof(b));Check(n>0,"read buffered track bytes");out.append(b,n);}}
int main(int argc,char** argv){
 if(argc!=2)return 2;std::string dir=argv[1];
 unsigned serial=0;int side=-1;Check(SabrAddress("youtube360sabr://12/video",&serial,&side)&&serial==12&&side==0,"recognize internal video handle");
 Check(!SabrAddress("youtube360sabr://12/video?url=https://evil.example")&&!SabrAddress("youtube360sabr://0/audio")&&!SabrAddress("youtube360sabr://4294967296/video")&&!SabrAddress("https://r1.googlevideo.com/a"),"reject malformed or foreign internal handles");
 const unsigned expected[]={0,127,128,16383,16384,2097151,2097152,268435455,268435456,0xffffffffu};std::string framing=Load(dir+"/framing.bin");size_t at=0;for(unsigned i=0;i<10;i++){unsigned n=0;Check(SabrWire::UInt(framing,at,n)&&n==expected[i],"decode independent UMP varint golden");}Check(at==framing.size(),"consume exact framing vector");
 std::string max;SabrWire::Int(max,3,(std::numeric_limits<SabrWire::U64>::max)());SabrWire::Proto proto(max);SabrWire::Field f;Check(proto.Next(f)&&f.key==3&&f.number==(std::numeric_limits<SabrWire::U64>::max)()&&!proto.Next(f)&&proto.Good(),"preserve full 64-bit protobuf integers");
 std::string overflow="\10"+std::string(10,'\xff');SabrWire::Proto bad(overflow);Check(!bad.Next(f)&&!bad.Good(),"reject overflowing protobuf varint");
 SabrConfig config=Config();SabrSession session(config);SabrHTTP http;for(int i=0;i<3;i++)http.responses.push_back(Load(dir+"/response"+SabrWire::Decimal(i)+".ump"));
 Check(session.Fetch(http)&&session.Primed(),"prime both HD tracks using independent UMP producer and real MP4 initializations");
 Check(http.requests.size()==1&&Parameter(http.requests[0].url,"rn")=="0"&&http.requests[0].url.find("rn=99")==std::string::npos,"send an ordinary SABR POST with monotonic request number");
 std::string request=session.Request();Save(dir+"/request.pb",request);
 Check(request.find("native-test")==std::string::npos&&request.find("access_token")==std::string::npos,"never place account credentials in streaming requests");
 std::string video,audio;for(int n=0;n<3;n++){if(n)Check(session.Fetch(http),"fetch subsequent fragment transaction");Drain(session,0,video);Drain(session,1,audio);}
 Check(session.Ended(0)&&session.Ended(1),"end both tracks after their final selected segments");Save(dir+"/received-video.mp4",video);Save(dir+"/received-audio.mp4",audio);
 Check(video==Load(dir+"/expected-video.mp4")&&audio==Load(dir+"/expected-audio.mp4"),"reconstruct real 1080p AVC and stereo AAC streams byte-for-byte");
 SabrSession duplicate(config);Check(duplicate.Feed(http.responses[0]),"initial duplicate test setup");size_t before=duplicate.Available(0)+duplicate.Available(1);Check(duplicate.Feed(http.responses[0])&&before==duplicate.Available(0)+duplicate.Available(1),"do not replay duplicate init or media segments");
 SabrSession truncated(config);Check(!truncated.Feed(http.responses[0].substr(0,http.responses[0].size()-1))&&truncated.Failed(),"fail truncated UMP instead of accepting partial HD media");
 SabrSession mismatch(config);Check(!mismatch.Feed(Load(dir+"/wrong-video.ump")),"reject segments for another video");
 SabrSession compressed(config);Check(!compressed.Feed(Load(dir+"/compressed.ump")),"do not decode unknown compression as MP4");
 SabrSession protection(config);Check(!protection.Feed(Load(dir+"/protection.ump"))&&protection.Protected()&&!protection.Primed(),"stop on Google's attestation requirement");
 SabrSession redirect(config);Check(!redirect.Feed(Load(dir+"/foreign-redirect.ump")),"reject SABR redirects outside Google media domains");
 SabrSession stalled(config);SabrHTTP empty;empty.responses.assign(3,Load(dir+"/empty.ump"));Check(stalled.Fetch(empty)&&stalled.Fetch(empty)&&!stalled.Fetch(empty),"bound no-progress streaming requests");
 SabrSession denied(config);SabrHTTP deny;deny.status=403;Check(!denied.Fetch(deny)&&deny.requests.size()==1,"surface media authorization failure without retrying alternate identities");
 SabrSession html(config);SabrHTTP page;page.type="text/html";page.responses.push_back("<html>error</html>");Check(!html.Fetch(page),"reject successful HTTP error pages");
 SabrSession backoff(config);SabrHTTP wait;wait.responses.assign(2,http.responses[0]);Check(backoff.Feed(Load(dir+"/backoff.ump"))&&backoff.Fetch(wait)&&wait.waited==250,"respect server-directed request backoff");
 SabrSession waitCancel(config);SabrHTTP canceled;canceled.waitOk=false;Check(waitCancel.Feed(Load(dir+"/backoff.ump"))&&!waitCancel.Fetch(canceled)&&canceled.requests.empty(),"cancel backoff without sending another request");
 SabrConfig seekConfig=config;seekConfig.startMs=4000;SabrSession seek(seekConfig);Check(seek.Feed(Load(dir+"/seek.ump"))&&seek.Primed()&&seek.StartMs()==4000,"timestamp restart receives fresh init and synchronized media near requested time");Save(dir+"/seek-request.pb",seek.Request());
 SabrHTTP clientHTTP;clientHTTP.responses.push_back(http.responses[0]);clientHTTP.player=Load(dir+"/player.json");Memory store;Client client(clientHTTP,store);std::string xml,error;
 Check(client.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=1080p",xml,error)&&xml.find("<height>1080</height>")!=std::string::npos&&xml.find("youtube360sabr://1/video")!=std::string::npos,"production preparation selects verified 1080p SABR instead of a 360p fallback");
 SabrSession* ready=client.TakeSabrSession();Check(ready&&ready->Primed()&&!client.TakeSabrSession(),"transfer playback ownership exactly once");delete ready;
 SabrHTTP clientDenied;clientDenied.status=405;clientDenied.player=clientHTTP.player;Client cannot(clientDenied,store);Check(!cannot.Handle("/v1/prepare.xml?id=jNQXAC9IVRw&quality=1080p",xml,error)&&error.find("HTTP 405")!=std::string::npos&&!cannot.TakeSabrSession(),"HTTP 405 cannot be reported as successful HD playback");
 std::cout<<count<<" SABR transport and real fragment checks passed\n";
}
