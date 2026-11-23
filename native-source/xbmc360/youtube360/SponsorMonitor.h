#ifndef YOUTUBE360_SPONSORMONITOR_H
#define YOUTUBE360_SPONSORMONITOR_H
namespace YT360 {
class SponsorMonitor {
 double m_last,m_target;unsigned m_at,m_lastAt;
public:
 unsigned requested,observed,timedOut;
 SponsorMonitor(){Reset();}
 void Reset(){m_last=-1;m_target=-1;m_at=m_lastAt=0;requested=observed=timedOut=0;}
 void Request(double position,double target,unsigned now){m_last=position;m_target=target;m_at=m_lastAt=now;requested++;}
 bool Observe(double position,unsigned now){
  bool jump=false;
  if(m_target>=0){
   if(now-m_at>5000){timedOut++;m_target=-1;}
   else if(m_last>=0&&position-m_last>(now-m_lastAt)/1000.0+0.75&&position>=m_target-0.4&&position<=m_target+3){observed++;m_target=-1;jump=true;}
  }
  m_last=position;m_lastAt=now;return jump;
 }
};
}
#endif
