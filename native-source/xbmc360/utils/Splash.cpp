#include "Splash.h"
#include "Log.h"
#include "guilib\GUIImage.h"
#include "filesystem\File.h"
#include "guilib\GUIButtonControl.h"

using namespace XFILE;

CSplash::CSplash(const CStdString& imageName)
{
	m_ImageName = imageName;
}

CSplash::~CSplash()
{
	Stop();
}

void CSplash::OnStartup()
{
}

void CSplash::OnExit()
{
}

void CSplash::Process()
{
 // Draw at full brightness. The old 50% gamma ramp visibly dimmed the logo.
 g_graphicsContext.TLock();
 g_graphicsContext.Get3DDevice()->Clear(0,NULL,D3DCLEAR_TARGET,0xff000000,0,0);
 g_graphicsContext.SetCameraPosition(CPoint(0,0));
 float w=g_graphicsContext.GetWidth()*0.34f,h=w*417.0f/999.0f;
 CGUIImage image(0,0,(g_graphicsContext.GetWidth()-w)*0.5f,(g_graphicsContext.GetHeight()-h)*0.5f,w,h,m_ImageName);
 image.SetAspectRatio(CAspectRatio::AR_KEEP);image.AllocResources();
 g_graphicsContext.ApplyStateBlock();image.Render();image.FreeResources();
 g_graphicsContext.Get3DDevice()->Present(NULL,NULL,NULL,NULL);g_graphicsContext.TUnlock();
 while(!m_bStop)Sleep(10);

}

bool CSplash::Start()
{
	if (m_ImageName.IsEmpty() || !CFile::Exists(m_ImageName))
	{
		CLog::Log(LOGDEBUG, "Splash image %s not found", m_ImageName.c_str());
		return false;
	}
	Create();
	return true;
}

void CSplash::Stop()
{
	StopThread();
}

bool CSplash::IsRunning()
{
	return (m_ThreadHandle != NULL);
}
