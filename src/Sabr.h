// Native VOD SABR/UMP transport. GPL-2.0-or-later.
// Wire definitions and UMP framing adapted from LuanRT/googlevideo (MIT).
// See assets/GoogleVideo-LICENSE.txt. No external server or token solver.
#ifndef YOUTUBE360_SABR_H
#define YOUTUBE360_SABR_H
#include "YouTubeClient.h"
#include <map>
#include <deque>
#include <algorithm>
#include <sstream>
#include <cstring>
#include <limits>
namespace YT360 {
namespace SabrWire {
#ifdef _MSC_VER
typedef unsigned __int64 U64;
#else
typedef unsigned long long U64;
#endif
inline void Var(std::string& out,U64 n){while(n>=128){out+=(char)((n&127)|128);n>>=7;}out+=(char)n;}
inline void Int(std::string& out,unsigned key,U64 n){Var(out,(U64)key<<3);Var(out,n);}
inline void Bytes(std::string& out,unsigned key,const std::string& s){Var(out,((U64)key<<3)|2);Var(out,s.size());out+=s;}
inline std::string Decimal(U64 n){std::ostringstream s;s<<n;return s.str();}
inline bool Number(const std::string& s,U64& n){n=0;if(s.empty()||s.size()>20)return false;for(size_t i=0;i<s.size();i++){if(s[i]<'0'||s[i]>'9'||n>((std::numeric_limits<U64>::max)()-(s[i]-'0'))/10)return false;n=n*10+s[i]-'0';}return true;}
struct Field {unsigned key,wire;U64 number;std::string data;Field():key(0),wire(0),number(0){}};
class Proto {
 const std::string& m_s;size_t m_at;unsigned m_count;bool m_ok;
 bool ReadVar(U64& n){n=0;for(unsigned i=0;i<10;i++){if(m_at==m_s.size())return false;unsigned c=(unsigned char)m_s[m_at++];if(i==9&&c>1)return false;n|=(U64)(c&127)<<(7*i);if(!(c&128))return true;}return false;}
public:
 Proto(const std::string& s):m_s(s),m_at(0),m_count(0),m_ok(true){}
 bool Next(Field& f){if(!m_ok||m_at==m_s.size())return false;f=Field();U64 tag,n;if(++m_count>8192||!ReadVar(tag)||!tag||tag>>3>536870911){m_ok=false;return false;}f.key=(unsigned)(tag>>3);f.wire=(unsigned)(tag&7);
  if(f.wire==0){if(!ReadVar(f.number))m_ok=false;}
  else if(f.wire==2){if(!ReadVar(n)||n>m_s.size()-m_at){m_ok=false;}else{f.data.assign(m_s,m_at,(size_t)n);m_at+=(size_t)n;}}
  else if(f.wire==1||f.wire==5){size_t nbytes=f.wire==1?8:4;if(nbytes>m_s.size()-m_at)m_ok=false;else m_at+=nbytes;}
  else m_ok=false;return m_ok;
 }
 bool Good()const{return m_ok&&m_at==m_s.size();}
};
inline bool UInt(const std::string& s,size_t& at,unsigned& n){if(at==s.size())return false;unsigned c=(unsigned char)s[at++],count=c<128?1:c<192?2:c<224?3:c<240?4:5;n=0;if(count-1>s.size()-at)return false;if(count==5){for(unsigned i=0;i<4;i++)n|=(unsigned)(unsigned char)s[at++]<<(8*i);}else{n=c&((1<<(8-count))-1);unsigned shift=8-count;for(unsigned i=1;i<count;i++,shift+=8)n|=(unsigned)(unsigned char)s[at++]<<shift;}return true;}
inline bool Base64(const std::string& s,std::string& out){out.clear();if(s.empty()||s.size()>262144)return false;unsigned bits=0,value=0;bool pad=false;for(size_t i=0;i<s.size();i++){char c=s[i];if(c=='='){pad=true;continue;}if(pad)return false;unsigned v;if(c>='A'&&c<='Z')v=c-'A';else if(c>='a'&&c<='z')v=c-'a'+26;else if(c>='0'&&c<='9')v=c-'0'+52;else if(c=='+'||c=='-')v=62;else if(c=='/'||c=='_')v=63;else return false;value=(value<<6)|v;bits+=6;if(bits>=8){bits-=8;out+=(char)(value>>bits);}}return !out.empty()&&bits<6;}
inline std::string Query(const std::string& url,const std::string& key,const std::string& value){size_t q=url.find('?');std::string out=url.substr(0,q);out+='?';bool first=true;size_t at=q==std::string::npos?url.size():q+1;while(at<url.size()){size_t end=url.find('&',at);if(end==std::string::npos)end=url.size();if(url.compare(at,key.size()+1,key+"=")!=0){if(!first)out+='&';out.append(url,at,end-at);first=false;}at=end+1;}if(!first)out+='&';return out+key+"="+Encode(value);}
inline bool InitMP4(const std::string& s){bool ftyp=false,moov=false;size_t at=0;while(at<s.size()){if(s.size()-at<8)return false;U64 n=0;for(unsigned i=0;i<4;i++)n=(n<<8)|(unsigned char)s[at+i];size_t header=8;if(n==1){if(s.size()-at<16)return false;header=16;n=0;for(unsigned i=8;i<16;i++)n=(n<<8)|(unsigned char)s[at+i];}if(n<header||n>s.size()-at)return false;if(s.compare(at+4,4,"ftyp")==0)ftyp=true;if(s.compare(at+4,4,"moov")==0)moov=true;at+=(size_t)n;}return ftyp&&moov;}
}
struct SabrFormat {
 unsigned itag,width,height,fps,bitrate;SabrWire::U64 modified;std::string xtags;
 SabrFormat():itag(0),width(0),height(0),fps(0),bitrate(0),modified(0){}
 std::string Wire()const{std::string s;SabrWire::Int(s,1,itag);if(modified)SabrWire::Int(s,2,modified);if(!xtags.empty())SabrWire::Bytes(s,3,xtags);return s;}
};
struct SabrConfig {
 std::string url,ustreamer,videoId,agent,clientVersion,osName,osVersion;unsigned clientName;
 SabrFormat video,audio;SabrWire::U64 durationMs,startMs;
 SabrConfig():clientName(3),durationMs(0),startMs(0){}
};
class SabrSession {
 typedef SabrWire::U64 U64;
 struct Track {
  std::deque<std::string> queue;size_t offset,queued;bool init,media,done;int last,first,endSegment;U64 begin,end,endTime;
  Track():offset(0),queued(0),init(false),media(false),done(false),last(-1),first(-1),endSegment(-1),begin(0),end(0),endTime(0){}
 } m_track[2];
 struct Pending {int side,segment;bool init,drop;U64 start,duration,length;std::string data;Pending():side(-1),segment(-1),init(false),drop(false),start(0),duration(0),length(0){}};
 struct Context {std::string value;bool active;Context():active(false){}};
 SabrConfig m_config;std::map<unsigned,Pending> m_pending;std::map<unsigned,Context> m_context;
 std::string m_cookie,m_error;unsigned m_request,m_stalls,m_delay,m_redirects;bool m_protection,m_failed;U64 m_firstVideo;
 bool Fail(const std::string& s){m_error=s;m_failed=true;m_pending.clear();return false;}
 int FormatSide(const std::string& data)const{SabrWire::Proto p(data);SabrWire::Field f;unsigned itag=0;U64 modified=0;std::string xtags;while(p.Next(f)){if(f.key==1&&f.wire==0)itag=(unsigned)f.number;else if(f.key==2&&f.wire==0)modified=f.number;else if(f.key==3&&f.wire==2)xtags=f.data;}if(!p.Good())return -1;for(int n=0;n<2;n++){const SabrFormat& fmt=n==0?m_config.video:m_config.audio;if(itag==fmt.itag&&(!modified||!fmt.modified||modified==fmt.modified)&&xtags==fmt.xtags)return n;}return -1;}
 bool Metadata(const std::string& data){SabrWire::Proto p(data);SabrWire::Field f;std::string id,format,mime;U64 end=0;int last=-1;while(p.Next(f)){if(f.key==1&&f.wire==2)id=f.data;else if(f.key==2&&f.wire==2)format=f.data;else if(f.key==3&&f.wire==0)end=f.number;else if(f.key==4&&f.wire==0&&f.number<1000000)last=(int)f.number;else if(f.key==5&&f.wire==2)mime=f.data;}if(!p.Good())return Fail("Malformed SABR format metadata.");if(id!=m_config.videoId)return Fail("SABR returned a different video.");int side=FormatSide(format);if(side<0)return true;if((side==0&&(mime.find("video/mp4")!=0||mime.find("avc1")==std::string::npos))||(side==1&&(mime.find("audio/mp4")!=0||mime.find("mp4a.40.2")==std::string::npos)))return Fail("SABR changed to an unsupported codec.");m_track[side].endSegment=last;m_track[side].endTime=end;return true;}
 bool Header(const std::string& data){SabrWire::Proto p(data);SabrWire::Field f;Pending h;unsigned id=256,itag=0,compression=0;std::string video,fmt,time;while(p.Next(f)){if(f.key==1&&f.wire==0&&f.number<256)id=(unsigned)f.number;else if(f.key==2&&f.wire==2)video=f.data;else if(f.key==3&&f.wire==0)itag=(unsigned)f.number;else if(f.key==7&&f.wire==0)compression=(unsigned)f.number;else if(f.key==8&&f.wire==0)h.init=f.number!=0;else if(f.key==9&&f.wire==0&&f.number<1000000)h.segment=(int)f.number;else if(f.key==11&&f.wire==0)h.start=f.number;else if(f.key==12&&f.wire==0)h.duration=f.number;else if(f.key==13&&f.wire==2)fmt=f.data;else if(f.key==14&&f.wire==0)h.length=f.number;else if(f.key==15&&f.wire==2)time=f.data;}
  if(!p.Good()||id>255||h.length>16*1024*1024||m_pending.size()>=64)return Fail("Invalid SABR media header.");
  if(video!=m_config.videoId)return Fail("SABR returned a different video.");if(compression)return Fail("Compressed SABR media is unsupported.");
  if(!fmt.empty())h.side=FormatSide(fmt);else if(itag==m_config.video.itag)h.side=0;else if(itag==m_config.audio.itag)h.side=1;
  if(h.side<0){h.drop=true;}else{Track& t=m_track[h.side];h.drop=h.init?t.init:(h.segment>=0&&h.segment<=t.last);}
  if(!time.empty()){SabrWire::Proto t(time);SabrWire::Field tf;U64 start=0,duration=0,scale=0;while(t.Next(tf))if(tf.wire==0){if(tf.key==1)start=tf.number;else if(tf.key==2)duration=tf.number;else if(tf.key==3)scale=tf.number;}if(!t.Good())return Fail("Malformed SABR media time.");if(scale&&scale<=1000000000&&start<((U64)1<<53)&&duration<((U64)1<<53)){if(!h.start)h.start=start*1000/scale;if(!h.duration)h.duration=(duration*1000+scale-1)/scale;}}
  if(h.start>7*24*3600*1000ULL||h.duration>3600*1000ULL)return Fail("SABR media time exceeds the playback limit.");
  if(m_pending.find(id)!=m_pending.end())return Fail("SABR reused an unfinished media header.");m_pending[id]=h;return true;
 }
 bool Finish(unsigned id){std::map<unsigned,Pending>::iterator i=m_pending.find(id);if(i==m_pending.end())return Fail("SABR ended an unknown media segment.");Pending& h=i->second;if(h.drop){m_pending.erase(i);return true;}Track& t=m_track[h.side];
  if(h.data.empty()||(h.length&&h.length!=h.data.size()))return Fail("SABR returned an incomplete media segment.");
  if(h.init){if(!SabrWire::InitMP4(h.data))return Fail("SABR initialization is not a complete MP4 header.");t.init=true;}
  else{if(!t.init)return Fail("SABR media arrived without MP4 initialization.");if(h.segment<0||!h.duration)return Fail("SABR media is missing a segment number or duration.");if(t.last>=0&&h.segment!=t.last+1)return Fail("SABR returned a gap in the selected track.");if(!t.media){t.begin=h.start;t.first=h.segment;if(h.side==0)m_firstVideo=h.start;}t.media=true;t.last=h.segment;t.end=h.start+h.duration;if((t.endSegment>=0&&h.segment>=t.endSegment)||(t.endTime&&t.end>=t.endTime)||(m_config.durationMs&&t.end+50>=m_config.durationMs))t.done=true;}
  if(m_track[0].queued+m_track[1].queued+h.data.size()>24*1024*1024)return Fail("SABR read-ahead exceeded the console memory limit.");t.queued+=h.data.size();t.queue.push_back(std::string());t.queue.back().swap(h.data);m_pending.erase(i);return true;
 }
 bool Part(unsigned kind,const std::string& data){
  if(kind==42)return Metadata(data);if(kind==20)return Header(data);
  if(kind==21){if(data.empty())return Fail("Empty SABR media part.");std::map<unsigned,Pending>::iterator i=m_pending.find((unsigned char)data[0]);if(i==m_pending.end())return Fail("SABR media has no matching header.");if(!i->second.drop){size_t pending=0;for(std::map<unsigned,Pending>::const_iterator p=m_pending.begin();p!=m_pending.end();++p)pending+=p->second.data.size();if(pending+data.size()-1>16*1024*1024)return Fail("SABR segment exceeds the console buffer limit.");i->second.data.append(data,1,data.size()-1);}return true;}
  if(kind==22){if(data.size()!=1)return Fail("Invalid SABR media-end part.");return Finish((unsigned char)data[0]);}
  if(kind==44)return Fail("YouTube returned a SABR streaming error.");if(kind==46)return Fail("YouTube requested a fresh playback session. Reopen the video.");
  if(kind==35){SabrWire::Proto p(data);SabrWire::Field f;while(p.Next(f)){if(f.key==7&&f.wire==2){if(f.data.size()>65536)return Fail("SABR cookie is too large.");m_cookie=f.data;}else if(f.key==4&&f.wire==0){if(f.number>5000)return Fail("YouTube requested a longer streaming backoff. Retry later.");m_delay=(unsigned)f.number;}}return p.Good()||Fail("Malformed SABR request policy.");}
  if(kind==43){SabrWire::Proto p(data);SabrWire::Field f;std::string url;while(p.Next(f))if(f.key==1&&f.wire==2)url=f.data;if(!p.Good()||!MediaURL(url)||++m_redirects>4)return Fail("Invalid or excessive SABR redirects.");m_config.url=url;return true;}
  if(kind==58){SabrWire::Proto p(data);SabrWire::Field f;unsigned status=0;while(p.Next(f))if(f.key==1&&f.wire==0)status=(unsigned)f.number;if(!p.Good())return Fail("Malformed SABR stream protection status.");if(status==2||status==3){m_protection=true;return Fail("Google requires stream attestation for this session. This native client cannot complete it.");}return true;}
  if(kind==57){SabrWire::Proto p(data);SabrWire::Field f;unsigned type=0,policy=0;bool active=false;std::string value;while(p.Next(f)){if(f.key==1&&f.wire==0)type=(unsigned)f.number;else if(f.key==3&&f.wire==2)value=f.data;else if(f.key==4&&f.wire==0)active=f.number!=0;else if(f.key==5&&f.wire==0)policy=(unsigned)f.number;}if(!p.Good()||!type||value.size()>16384)return Fail("Malformed SABR session context.");if(m_context.find(type)==m_context.end()&&m_context.size()>=64)return Fail("Too many SABR session contexts.");if(policy!=2||m_context.find(type)==m_context.end()){m_context[type].value=value;m_context[type].active=active;}return true;}
  if(kind==59){SabrWire::Proto p(data);SabrWire::Field f;while(p.Next(f)){if(f.key<1||f.key>3)continue;std::vector<unsigned> types;if(f.wire==0)types.push_back((unsigned)f.number);else if(f.wire==2){size_t at=0;while(at<f.data.size()){U64 n=0;unsigned shift=0;bool complete=false;for(unsigned j=0;j<5&&at<f.data.size();j++,shift+=7){unsigned c=(unsigned char)f.data[at++];n|=(U64)(c&127)<<shift;if(!(c&128)){complete=true;break;}}if(!complete||n>0x7fffffff)return Fail("Invalid packed SABR context policy.");types.push_back((unsigned)n);}}for(size_t i=0;i<types.size();i++){std::map<unsigned,Context>::iterator c=m_context.find(types[i]);if(c==m_context.end())continue;if(f.key==3)m_context.erase(c);else c->second.active=f.key==1;}}return p.Good()||Fail("Malformed SABR context policy.");}
  return true;
 }
public:
 explicit SabrSession(const SabrConfig& c):m_config(c),m_request(0),m_stalls(0),m_delay(0),m_redirects(0),m_protection(false),m_failed(false),m_firstVideo(c.startMs){}
 const SabrConfig& Config()const{return m_config;}const std::string& Error()const{return m_error;}bool Failed()const{return m_failed;}bool Protected()const{return m_protection;}bool Primed()const{return !m_failed&&m_track[0].init&&m_track[1].init&&m_track[0].media&&m_track[1].media;}bool Ended(int side)const{return m_track[side].done&&m_track[side].queued==0;}size_t Available(int side)const{return m_track[side].queued;}U64 StartMs()const{return m_firstVideo;}unsigned DelayMs()const{return m_delay;}
 std::string Request()const{
  using namespace SabrWire;std::string abr,cap,video,audio,body,context,client;
  Int(video,1,2);Int(video,2,0);Int(video,3,m_config.video.height);Int(video,4,m_config.video.width);Int(video,11,m_config.video.fps);Int(video,12,m_config.video.bitrate);Int(video,15,0);Bytes(cap,1,video);Int(audio,1,1);Int(audio,2,2);Int(audio,3,m_config.audio.bitrate);Bytes(cap,2,audio);Int(cap,5,3);
  U64 time=m_config.startMs;if(m_track[0].media&&m_track[1].media)time=(std::min)(m_track[0].end,m_track[1].end);
  Int(abr,16,m_config.video.height);Int(abr,18,m_config.video.width);Int(abr,19,m_config.video.height);Int(abr,21,m_config.video.height);Int(abr,22,0);Int(abr,23,12000000);Int(abr,26,3);Int(abr,28,time);Int(abr,29,0);Int(abr,34,2);Int(abr,36,0);Bytes(abr,38,cap);Int(abr,39,0);Int(abr,40,3);Int(abr,58,0);Int(abr,71,1);Int(abr,85,0);Bytes(body,1,abr);Int(body,4,m_config.startMs);Bytes(body,5,m_config.ustreamer);
  for(int n=0;n<2;n++){const Track& t=m_track[n];const SabrFormat& fmt=n==0?m_config.video:m_config.audio;if(t.init)Bytes(body,2,fmt.Wire());if(t.media){std::string range,timing;Bytes(range,1,fmt.Wire());Int(range,2,t.begin);Int(range,3,t.end-t.begin);Int(range,4,t.first);Int(range,5,t.last);Int(timing,1,t.begin);Int(timing,2,t.end-t.begin);Int(timing,3,1000);Bytes(range,6,timing);Bytes(body,3,range);}}
  Bytes(body,16,m_config.audio.Wire());Bytes(body,17,m_config.video.Wire());Int(client,16,m_config.clientName);Bytes(client,17,m_config.clientVersion);if(!m_config.osName.empty())Bytes(client,18,m_config.osName);if(!m_config.osVersion.empty())Bytes(client,19,m_config.osVersion);Bytes(context,1,client);if(!m_cookie.empty())Bytes(context,3,m_cookie);
  for(std::map<unsigned,Context>::const_iterator i=m_context.begin();i!=m_context.end();++i){if(i->second.active){std::string c;Int(c,1,i->first);Bytes(c,2,i->second.value);Bytes(context,5,c);}else Int(context,6,i->first);}Bytes(body,19,context);return body;
 }
 bool Feed(const std::string& body){if(m_failed)return false;if(body.empty()||body.size()>16*1024*1024)return Fail("Empty or oversized SABR response.");size_t at=0;unsigned parts=0;while(at<body.size()){unsigned kind=0,size=0;if(++parts>65536||!SabrWire::UInt(body,at,kind)||!SabrWire::UInt(body,at,size)||size>body.size()-at)return Fail("Truncated or malformed UMP response.");std::string data(body,at,size);at+=size;if(!Part(kind,data))return false;}return true;}
 bool Fetch(Transport& http){if(m_failed)return false;if(!MediaURL(m_config.url)||m_config.ustreamer.empty())return Fail("Incomplete SABR playback configuration.");if(m_delay&&!http.Wait(m_delay))return Fail("SABR request cancelled during backoff.");size_t before=m_track[0].queued+m_track[1].queued;U64 end=m_track[0].end+m_track[1].end;std::vector<std::string> headers;headers.push_back("Content-Type: application/x-protobuf");headers.push_back("Accept: application/vnd.yt-ump");headers.push_back("Accept-Encoding: identity");headers.push_back("User-Agent: "+m_config.agent);std::string url=SabrWire::Query(m_config.url,"rn",SabrWire::Decimal(m_request++));Reply r=http.Send("POST",url,Request(),headers);if(!r.error.empty())return Fail(r.error);if(r.status!=200)return Fail("SABR media request returned HTTP "+SabrWire::Decimal(r.status)+".");if(r.contentType.compare(0,22,"application/vnd.yt-ump")!=0)return Fail("SABR returned an unsupported content type.");m_delay=0;if(!Feed(r.body))return false;bool progress=m_track[0].queued+m_track[1].queued>before||m_track[0].end+m_track[1].end>end;if(!progress){if(++m_stalls>=3)return Fail("SABR returned no new selected media after three requests.");}else{m_stalls=0;m_redirects=0;}http.Trace("SABR response "+SabrWire::Decimal(m_request)+": AVC buffered to "+SabrWire::Decimal(m_track[0].end)+" ms; AAC to "+SabrWire::Decimal(m_track[1].end)+" ms");return true;}
 int Read(int side,void* buffer,size_t bytes){if(side<0||side>1||!buffer||!bytes||m_failed)return -1;Track& t=m_track[side];size_t total=0;while(total<bytes&&!t.queue.empty()){const std::string& s=t.queue.front();size_t n=(std::min)(bytes-total,s.size()-t.offset);std::memcpy((char*)buffer+total,s.data()+t.offset,n);total+=n;t.offset+=n;t.queued-=n;if(t.offset==s.size()){t.queue.pop_front();t.offset=0;}}return (int)total;}
};
inline bool SabrAddress(const std::string& url,unsigned* serial=0,int* side=0){const std::string prefix="youtube360sabr://";if(url.compare(0,prefix.size(),prefix))return false;size_t slash=url.find('/',prefix.size());if(slash==std::string::npos)return false;SabrWire::U64 n=0;if(!SabrWire::Number(url.substr(prefix.size(),slash-prefix.size()),n)||!n||n>0xffffffff)return false;std::string track=url.substr(slash+1);if(track!="video"&&track!="audio")return false;if(serial)*serial=(unsigned)n;if(side)*side=track=="video"?0:1;return true;}
inline bool SabrPair(const std::string& video,const std::string& audio){unsigned v=0,a=0;int vs=-1,as=-1;return SabrAddress(video,&v,&vs)&&SabrAddress(audio,&a,&as)&&v==a&&vs==0&&as==1;}
}
#endif
