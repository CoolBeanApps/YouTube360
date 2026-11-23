#ifndef H_CDVDFACTORYDEMUXER
#define H_CDVDFACTORYDEMUXER
#include <string>

class CDVDDemux;
class CDVDInputStream;

class CDVDFactoryDemuxer
{
public:
	static CDVDDemux* CreateDemuxer(CDVDInputStream* pInputStream,const std::string& audioURL="");
};

#endif //H_CDVDFACTORYDEMUXER
