// Exercise the production paired demuxer using deterministic packet sources.
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
typedef std::string CStdString;
const double DVD_NOPTS_VALUE=-1e300;
enum StreamType {STREAM_NONE,STREAM_AUDIO,STREAM_VIDEO,STREAM_DATA};
struct CDemuxStream {int iId;StreamType type;CDemuxStream():iId(0),type(STREAM_NONE){}};
struct DemuxPacket {int iStreamId,iSize;double dts,pts;};
static int packets=0,checks=0;
struct CDVDDemuxUtils {
 static DemuxPacket* AllocateDemuxPacket(){packets++;DemuxPacket* p=new DemuxPacket();p->iStreamId=-1;p->dts=p->pts=DVD_NOPTS_VALUE;return p;}
 static void FreeDemuxPacket(DemuxPacket* p){if(p){packets--;delete p;}}
};
struct CDVDInputStream {virtual ~CDVDInputStream(){}};
struct CDVDDemux {
 virtual ~CDVDDemux(){}
 virtual DemuxPacket* Read()=0;virtual void Reset()=0;virtual void Abort()=0;virtual void Flush()=0;
 virtual bool SeekTime(int,bool,double*)=0;virtual void SetSpeed(int)=0;virtual int GetStreamLength()=0;
 virtual CDemuxStream* GetStream(int)=0;virtual int GetNrOfStreams()=0;virtual std::string GetFileName()=0;
 virtual void GetStreamCodecName(int,CStdString&){}
};
#include "PairedDemux.h"
static void Check(bool ok,const char* message){checks++;if(!ok){std::fprintf(stderr,"FAIL %s\n",message);std::exit(1);}}
struct Source:CDVDDemux {
 CDemuxStream streams[3];std::vector<DemuxPacket> data;size_t at;int seeks,target,flushes,resets,speed;bool aborted,seekOK;
 Source(StreamType type,int id):at(0),seeks(0),target(-1),flushes(0),resets(0),speed(1),aborted(false),seekOK(true){streams[id].type=type;streams[id].iId=id;}
 void Add(int id,double dts,double pts=DVD_NOPTS_VALUE){DemuxPacket p;p.iStreamId=id;p.iSize=100;p.dts=dts;p.pts=pts==DVD_NOPTS_VALUE?dts:pts;data.push_back(p);}
 DemuxPacket* Read(){if(at==data.size())return 0;DemuxPacket* p=CDVDDemuxUtils::AllocateDemuxPacket();*p=data[at++];return p;}
 void Reset(){resets++;at=0;}void Abort(){aborted=true;}void Flush(){flushes++;}
 bool SeekTime(int time,bool,double* start){seeks++;target=time;if(!seekOK)return false;at=0;while(at<data.size()&&data[at].dts<time*1000)at++;if(start)*start=time*1000;return true;}
 void SetSpeed(int value){speed=value;}int GetStreamLength(){return 1000;}
 CDemuxStream* GetStream(int id){return id>=0&&id<3?&streams[id]:0;}int GetNrOfStreams(){return 3;}
 std::string GetFileName(){return "https://r1.googlevideo.com/test";}
};
int main(){
 {Source* v=new Source(STREAM_VIDEO,2);Source* a=new Source(STREAM_AUDIO,1);
  v->Add(0,0);v->Add(2,0);v->Add(2,100000,200000);v->Add(2,200000,100000);
  a->Add(1,0);a->Add(1,50000);a->Add(1,150000);a->Add(1,250000);
  YT360::PairedDemux pair(v,a,new CDVDInputStream());Check(pair.Open(),"discover separate video and audio tracks");
  Check(pair.GetNrOfStreams()==2,"expose exactly two tracks");Check(pair.GetStream(0)->type==STREAM_VIDEO&&pair.GetStream(0)->iId==0,"map video track ID");Check(pair.GetStream(1)->type==STREAM_AUDIO&&pair.GetStream(1)->iId==1,"map audio track ID");
  const int ids[]={0,1,1,0,1,0,1};const double times[]={0,0,50000,100000,150000,200000,250000};
  for(int n=0;n<7;n++){DemuxPacket* p=pair.Read();Check(p&&p->iStreamId==ids[n]&&p->dts==times[n],"interleave by decode time, including B frames");CDVDDemuxUtils::FreeDemuxPacket(p);}
  Check(!pair.Read(),"finish when both streams end");
  double start=0;Check(pair.SeekTime(100,true,&start),"seek both streams after EOF");Check(v->target==100&&a->target==100&&start==100000,"same target for video and audio");
  DemuxPacket* p=pair.Read();Check(p&&p->iStreamId==0&&p->dts==100000,"seek clears old pending packets");CDVDDemuxUtils::FreeDemuxPacket(p);
  pair.SetSpeed(0);Check(v->speed==0&&a->speed==0,"pause both demuxers");
  pair.Flush();Check(v->flushes==1&&a->flushes==1,"flush both demuxers");
  pair.Reset();Check(v->resets==1&&a->resets==1,"reset both demuxers");
  a->seekOK=false;Check(!pair.SeekTime(200,false,0)&&!pair.Read(),"stop rather than continue with a failed audio seek");
  pair.Abort();Check(v->aborted&&a->aborted&&!pair.Read(),"abort both network reads");
 }
 Check(packets==0,"release pending packets on destruction");
 {Source* v=new Source(STREAM_VIDEO,2);Source* a=new Source(STREAM_AUDIO,1);v->Add(2,0);v->Add(2,100000);a->Add(1,DVD_NOPTS_VALUE);a->Add(1,DVD_NOPTS_VALUE);
  YT360::PairedDemux pair(v,a,new CDVDInputStream());Check(pair.Open(),"open streams with missing timestamps");
  for(int n=0;n<4;n++){DemuxPacket* p=pair.Read();Check(p&&p->iStreamId==n%2,"alternate when a stream lacks a timestamp");CDVDDemuxUtils::FreeDemuxPacket(p);}
 }
 {Source* v=new Source(STREAM_VIDEO,2);Source* a=new Source(STREAM_AUDIO,1);v->Add(-1,0);v->Add(2,100);a->Add(1,100);
  YT360::PairedDemux pair(v,a,new CDVDInputStream());Check(pair.Open(),"open control packet fixture");DemuxPacket* p=pair.Read();Check(p&&p->iStreamId==-1,"preserve demux control packets");CDVDDemuxUtils::FreeDemuxPacket(p);
 }
 {YT360::PairedDemux pair(new Source(STREAM_VIDEO,2),new Source(STREAM_DATA,1),new CDVDInputStream());Check(!pair.Open()&&pair.GetNrOfStreams()==0,"reject a missing audio track");}
 Check(packets==0,"no packet leaks in EOF, control, or rejected streams");std::printf("%d paired demux checks passed\n",checks);return 0;
}
