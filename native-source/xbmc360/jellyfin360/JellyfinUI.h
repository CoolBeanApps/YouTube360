#pragma once
#include <string>
#include "Protocol.h"
class TiXmlDocument;
namespace JF360 {
 bool Connection(Config& config);
 bool Request(const std::string& route,TiXmlDocument& doc,std::string& error);
 void NoticeUI(const std::string& message,const std::string& detail="");
 void Busy(bool active,const char* phase="Loading",int progress=0);
 bool IsBusy(); bool ActivePlayback(); void Controls(); void UpdatePlaybackUI();
 bool PlaybackAction(int action); void PlaybackEnded(bool ended); void CheckPlaybackError();
 void CaptureLog(int level,const char* text);
 void ReplaySeekFailed(const std::string& path,double seconds);
 bool ObserveInput(int action);
 void UpdateTimedText();
 bool LocalCaptions();bool RatingOverlay();bool SeekOverlay();
 std::string Redact(const std::string& text);
}
