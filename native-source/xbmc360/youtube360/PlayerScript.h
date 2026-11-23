#ifndef YOUTUBE360_PLAYER_SCRIPT_H
#define YOUTUBE360_PLAYER_SCRIPT_H
#include "YouTubeClient.h"
#include "ScriptLimits.h"
namespace YT360 {
class DukScript:public PlayerScript {
public:
 typedef unsigned (*Ticks)();
 DukScript(const std::string& assetDirectory,Ticks ticks=0);
 virtual ~DukScript();
 bool Prepare(const std::string& source,std::string& prepared,std::string& error);
 bool Load(const std::string& prepared,std::string& error);
 bool Decode(const std::string& signature,const std::string& n,std::string& signatureOut,std::string& nOut,std::string& error);
 void Reset();size_t PeakBytes() const;
private:
 void* m_context;void* m_limits;std::string m_directory;Ticks m_ticks;size_t m_peak;
 bool Initialize(std::string& error);
 bool Eval(const std::string& source,std::string& error);
 void Budget(unsigned milliseconds);
};
}
#endif
