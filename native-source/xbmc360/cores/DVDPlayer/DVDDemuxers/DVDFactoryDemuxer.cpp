#include "DVDFactoryDemuxer.h"

#include "../DVDInputStreams/DVDInputStream.h"
//#include "DVDInputStreams/DVDInputStreamHttp.h"

#include "DVDDemuxFFmpeg.h"
#include "DVDDemuxUtils.h"
#include "../DVDClock.h"
#include "../DVDInputStreams/DVDInputStreamFile.h"
#include "youtube360/YouTubeClient.h"
#include "youtube360/Sabr.h"
#include "youtube360/PairedDemux.h"
//#include "DVDDemuxShoutcast.h"
#ifdef HAS_FILESYSTEM
#include "DVDDemuxHTSP.h"
#endif

using namespace std;

CDVDDemux* CDVDFactoryDemuxer::CreateDemuxer(CDVDInputStream* pInputStream,const std::string& audioURL)
{
 if(!audioURL.empty()){
  bool sabr=YT360::SabrPair(pInputStream->GetFileName(),audioURL);
  if(!sabr&&(!YT360::MediaURL(audioURL)||!YT360::MediaURL(pInputStream->GetFileName())))return NULL;
  auto_ptr<CDVDInputStreamFile> input(new CDVDInputStreamFile());
  auto_ptr<CDVDDemuxFFmpeg> video(new CDVDDemuxFFmpeg()),audio(new CDVDDemuxFFmpeg());
  if(!video->Open(pInputStream)||!input->Open(audioURL.c_str(),"audio/mp4")||!audio->Open(input.get()))return NULL;
  auto_ptr<YT360::PairedDemux> pair(new YT360::PairedDemux(video.release(),audio.release(),input.release()));
  if(!pair->Open())return NULL;
  return pair.release();
 }
/*
	if(pInputStream->IsStreamType(DVDSTREAM_TYPE_HTTP))
	{
		CDVDInputStreamHttp* pHttpStream = (CDVDInputStreamHttp*)pInputStream;
		CHttpHeader *header = pHttpStream->GetHttpHeader();

		// Check so we got the meta information as requested in our http header
		if(header->GetValue("icy-metaint").length() > 0)
		{
			auto_ptr<CDVDDemuxShoutcast> demuxer(new CDVDDemuxShoutcast());
			if(demuxer->Open(pInputStream))
				return demuxer.release();
			else
				return NULL;
		}
	}
*/
#ifdef HAS_FILESYSTEM
	if(pInputStream->IsStreamType(DVDSTREAM_TYPE_HTSP))
	{
		auto_ptr<CDVDDemuxHTSP> demuxer(new CDVDDemuxHTSP());
		if(demuxer->Open(pInputStream))
			return demuxer.release();
		else
			return NULL;
	}
#endif
	auto_ptr<CDVDDemuxFFmpeg> demuxer(new CDVDDemuxFFmpeg());
	if(demuxer->Open(pInputStream))
		return demuxer.release();
	else
		return NULL;
}
