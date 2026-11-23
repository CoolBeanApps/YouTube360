// Internal byte streams backed by the native SABR session, never an HTTP bridge.
#ifndef YOUTUBE360_SABRFILE_H
#define YOUTUBE360_SABRFILE_H
#include "filesystem/IFile.h"
#include "YouTubeNative.h"
namespace XFILE {
class CSabrFile:public IFile {
 void* m_handle;int64_t m_position;
public:
 CSabrFile():m_handle(0),m_position(0){}virtual ~CSabrFile(){Close();}
 virtual bool Open(const CURL& url){Close();m_handle=YT360Native::OpenSabr(url.Get().c_str());m_position=0;return m_handle!=0;}
 virtual void Close(){if(m_handle)YT360Native::CloseSabr(m_handle);m_handle=0;}
 virtual unsigned int Read(void* p,int64_t bytes){if(!m_handle||bytes<=0)return 0;int n=YT360Native::ReadSabr(m_handle,p,(unsigned int)(bytes>1024*1024?1024*1024:bytes));if(n>0)m_position+=n;return n>0?(unsigned int)n:0;}
 virtual int64_t Seek(int64_t at,int whence){if(whence==0x10)return 0;if((whence==SEEK_CUR&&at==0)||(whence==SEEK_SET&&at==m_position))return m_position;return -1;}
 virtual int64_t GetPosition(){return m_position;}virtual int64_t GetLength(){return 0;}
 virtual int Stat(const CURL&,struct __stat64*){return -1;}virtual int GetChunkSize(){return 1;}
 virtual int IoControl(EIoControl request,void*){return request==IOCTRL_SEEK_POSSIBLE?0:-1;}
 virtual CStdString GetContent(){return "video/mp4";}
};
}
#endif
