// Included after DVD demux/input declarations. Also exercised with host demux adapters.
#ifndef YOUTUBE360_PAIREDDEMUX_H
#define YOUTUBE360_PAIREDDEMUX_H
namespace YT360 {
class PairedDemux:public CDVDDemux {
 CDVDDemux* m_demux[2];CDVDInputStream* m_audioInput;
 DemuxPacket* m_pending[2];int m_stream[2];bool m_ended[2],m_failed;volatile bool m_aborted;int m_turn;
 void Clear(){for(int n=0;n<2;n++){if(m_pending[n])CDVDDemuxUtils::FreeDemuxPacket(m_pending[n]);m_pending[n]=0;m_ended[n]=false;}}
 DemuxPacket* Next(int side){
  for(int attempts=0;attempts<128;attempts++){
   DemuxPacket* p=m_demux[side]->Read();if(!p){m_ended[side]=true;return 0;}
   if(p->iStreamId<0)return p;
   if(p->iStreamId==m_stream[side]){p->iStreamId=side;return p;}
   CDVDDemuxUtils::FreeDemuxPacket(p);
  }
  return CDVDDemuxUtils::AllocateDemuxPacket();
 }
 static double Stamp(const DemuxPacket* p){return p->dts!=DVD_NOPTS_VALUE?p->dts:p->pts;}
public:
 // Takes ownership of both demuxers and only the auxiliary input stream.
 PairedDemux(CDVDDemux* video,CDVDDemux* audio,CDVDInputStream* audioInput):m_audioInput(audioInput),m_failed(false),m_aborted(false),m_turn(0){
  m_demux[0]=video;m_demux[1]=audio;for(int n=0;n<2;n++){m_pending[n]=0;m_stream[n]=-1;m_ended[n]=false;}
 }
 virtual ~PairedDemux(){Clear();delete m_demux[0];delete m_demux[1];delete m_audioInput;}
 bool Open(){
  for(int side=0;side<2;side++){
   m_stream[side]=-1;
   for(int id=0;id<m_demux[side]->GetNrOfStreams();id++){
    CDemuxStream* s=m_demux[side]->GetStream(id);
    if(s&&s->type==(side==0?STREAM_VIDEO:STREAM_AUDIO)){m_stream[side]=id;break;}
   }
   if(m_stream[side]<0){m_failed=true;return false;}
  }
  m_failed=false;return true;
 }
 virtual DemuxPacket* Read(){
  if(m_aborted||m_failed)return 0;
  for(int n=0;n<2;n++)if(!m_pending[n]&&!m_ended[n])m_pending[n]=Next(n);
  if(m_aborted)return 0;
  int side;
  if(!m_pending[0])side=1;
  else if(!m_pending[1])side=0;
  else if(m_pending[0]->iStreamId<0)side=0;
  else if(m_pending[1]->iStreamId<0)side=1;
  else {double v=Stamp(m_pending[0]),a=Stamp(m_pending[1]);side=v==DVD_NOPTS_VALUE||a==DVD_NOPTS_VALUE?m_turn:(v<=a?0:1);}
  DemuxPacket* result=m_pending[side];m_pending[side]=0;m_turn=1-side;return result;
 }
 virtual bool SeekTime(int time,bool backwards=false,double* startpts=0){
  Clear();double videoStart=DVD_NOPTS_VALUE,audioStart=DVD_NOPTS_VALUE;
  bool v=m_demux[0]->SeekTime(time,backwards,&videoStart),a=m_demux[1]->SeekTime(time,true,&audioStart);
  if(!v||!a){m_failed=true;return false;}
  if(startpts)*startpts=videoStart;
  m_failed=false;return true;
 }
 virtual void Reset(){Clear();m_demux[0]->Reset();m_demux[1]->Reset();Open();}
 virtual void Abort(){m_aborted=true;m_demux[0]->Abort();m_demux[1]->Abort();}
 virtual void Flush(){Clear();m_demux[0]->Flush();m_demux[1]->Flush();}
 virtual void SetSpeed(int speed){m_demux[0]->SetSpeed(speed);m_demux[1]->SetSpeed(speed);}
 virtual int GetStreamLength(){int v=m_demux[0]->GetStreamLength(),a=m_demux[1]->GetStreamLength();return v>a?v:a;}
 virtual CDemuxStream* GetStream(int id){if(id<0||id>1||m_stream[id]<0)return 0;CDemuxStream* s=m_demux[id]->GetStream(m_stream[id]);if(s)s->iId=id;return s;}
 virtual int GetNrOfStreams(){return m_failed?0:2;}
 virtual std::string GetFileName(){return m_demux[0]->GetFileName();}
 virtual void GetStreamCodecName(int id,CStdString& name){if(id>=0&&id<2)m_demux[id]->GetStreamCodecName(m_stream[id],name);}
};
}
#endif
