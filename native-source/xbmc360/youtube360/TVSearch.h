// Search request generations keep cancelled responses out of the TV UI.
#ifndef YOUTUBE360_TVSEARCH_H
#define YOUTUBE360_TVSEARCH_H
#include <string>
namespace YT360 {
class TVSearch {
 unsigned m_revision,m_finished,m_due;
public:
 TVSearch():m_revision(1),m_finished(0),m_due(0){}
 void Change(unsigned now,unsigned delay){if(!++m_revision)++m_revision;m_due=now+delay;}
 unsigned Revision() const{return m_revision;}
 bool Current(unsigned revision) const{return revision==m_revision;}
 bool Ready(unsigned now) const{return m_finished!=m_revision&&(int)(now-m_due)>=0;}
 bool Finish(unsigned revision){if(!Current(revision))return false;m_finished=revision;return true;}
 static std::string Query(const std::string& text){
  size_t first=text.find_first_not_of(" \t\r\n");
  if(first==std::string::npos)return "";
  return text.substr(first,text.find_last_not_of(" \t\r\n")-first+1);
 }
};
}
#endif
