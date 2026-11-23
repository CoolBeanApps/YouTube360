#pragma once
#include <string>
namespace YT360Native {
 void Initialize();
 bool Dispatch(const std::string& address,std::string& xml,std::string& error,volatile long* cancel=0,int timeoutSeconds=25);
 bool Address(const std::string& address);
 void SignIn(); void ConfigureGoogle(); void SignOut();void CancelSignIn();
 void RefreshAccount();
 bool PollLogin(); void SponsorSettings();
 double SponsorTarget(double position);
 void ResetSponsor();
 std::string MediaAgent(const std::string& url);
 void TestConnection();
 std::string CurrentVideo();
 std::string SponsorLabel();std::string DebugState();
 void RegisterSabr(const std::string& videoAddress,void* session);
 void* OpenSabr(const std::string& address);
 int ReadSabr(void* handle,void* buffer,unsigned bytes);
 void CloseSabr(void* handle);
 void AbortSabr(const std::string& address);
 double SabrStartSeconds(const std::string& address);
}
