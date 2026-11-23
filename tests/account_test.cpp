#include "TestSupport.h"
#include "TVPlayerLayout.h"
#include <limits>
const std::string channel="UCabcdefghijklmnopqrstuv";
struct AccountHTTP:Fake {
 bool subscribed;int listStatus,writeStatus;std::string resourceId,target;
 AccountHTTP():subscribed(false),listStatus(200),writeStatus(200),resourceId("own-subscription-42"),target(channel){}
 Reply Send(const std::string& method,const std::string& url,const std::string& body,const std::vector<std::string>& headers){
  if(url.find("www.googleapis.com/youtube/v3/subscriptions")==std::string::npos)return Fake::Send(method,url,body,headers);
  Request q;q.method=method;q.url=url;q.body=body;q.heads=headers;requests.push_back(q);Reply r;r.status=method=="GET"?listStatus:writeStatus;
  if(r.status>=400){r.body="{\"error\":{\"message\":\"Not permitted\"}}";return r;}
  if(method=="DELETE"){subscribed=false;r.status=writeStatus==200?204:writeStatus;return r;}
  if(method=="POST"){subscribed=true;r.body="{\"id\":\""+resourceId+"\"}";return r;}
  r.body=subscribed?"{\"items\":[{\"id\":\""+resourceId+"\",\"snippet\":{\"resourceId\":{\"channelId\":\""+target+"\"}}}]}":"{\"items\":[]}";return r;
 }
};
static void Account(Memory& m,const std::string& scope){m.data["google"]="{\"client_id\":\"test-client\",\"client_secret\":\"test-secret\"}";m.data["account"]="{\"client_id\":\"test-client\",\"access_token\":\"own-account-token\",\"expires_at\":20000000000,\"scope\":\""+scope+"\"}";}
int main(){
 std::string xml,error;AccountHTTP guestHTTP;Memory guestStore;Client guest(guestHTTP,guestStore);
 Check(guest.Handle("/v1/subscription.xml?channel="+channel,xml,error)&&xml.find("<signedin>false</signedin>")!=std::string::npos&&guestHTTP.requests.empty(),"guest channel page does not call private Google subscription API");
 Check(!guest.Handle("/v1/subscribe?channel="+channel+"&subscribed=1",xml,error)&&guestHTTP.requests.empty(),"signed-out subscribe cannot send an account write");
 Check(!guest.Handle("/v1/subscribe?channel=not-a-channel&subscribed=1",xml,error),"reject invalid channel identifier before networking");
 Check(!guest.ImportGoogleConfig("{broken",error)&&guestStore.data["google"].empty(),"malformed setup JSON cannot replace Google configuration");
 Check(!guest.ImportGoogleConfig("{\"web\":{\"client_id\":\"web-client\"}}",error),"reject a web OAuth client import");
 Check(guest.ImportGoogleConfig("{\"installed\":{\"client_id\":\"registered-tv-client.apps.googleusercontent.com\",\"client_secret\":\"private-setup-secret\"}}",error),"import Google-issued installed-client JSON without typing credentials");
 Check(guest.Handle("/v1/auth/status",xml,error)&&xml.find("<configured>true</configured>")!=std::string::npos&&xml.find("private-setup-secret")==std::string::npos,"setup status never exposes the imported client secret");
 Check(guest.Handle("/v1/auth/start?manage=1",xml,error)&&xml.find("ABCD-EFGH")!=std::string::npos&&xml.find("private-device-code")==std::string::npos,"configured app requests the normal phone approval code");
 Check(guestHTTP.requests.back().body.find("scope=https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fyoutube")!=std::string::npos,"request the TV-supported scope required for Subscribe");
 Memory late;AccountHTTP lateHTTP;Client lateClient(lateHTTP,late);late.data["google"]="{\"installed\":{\"client_id\":\"new-tv-client\",\"client_secret\":\"local-secret\"}}";
 Check(lateClient.Handle("/v1/auth/reload",xml,error)&&xml.find("<configured>true</configured>")!=std::string::npos,"load a setup file added after app startup");
 Memory own;Account(own,"https://www.googleapis.com/auth/youtube");AccountHTTP http;Client account(http,own);
 Check(account.ImportGoogleConfig(own.data["google"],error)&&account.SignedIn(),"reloading unchanged configuration preserves saved login");
 Check(account.Handle("/v1/subscription.xml?channel="+channel,xml,error)&&xml.find("<subscribed>false</subscribed>")!=std::string::npos,"read current subscription state for the authenticated viewer");
 Check(Parameter(http.requests.back().url,"mine")=="true"&&Parameter(http.requests.back().url,"forChannelId")==channel,"query the viewer's subscriptions filtered by target channel");
 Check(account.Handle("/v1/subscribe?channel="+channel+"&subscribed=1",xml,error)&&xml.find("<subscribed>true</subscribed>")!=std::string::npos,"show Subscribed only after Google accepts insert");
 Request inserted=http.requests.back();V body;Check(inserted.method=="POST"&&ParseJSON(inserted.body,body,error)&&body.serialize().find(channel)!=std::string::npos,"insert the selected channel resource with an authenticated POST");
 size_t n=http.requests.size();Check(account.Handle("/v1/subscribe?channel="+channel+"&subscribed=1",xml,error)&&http.requests.size()==n+1&&http.requests.back().method=="GET","retrying Subscribe does not duplicate an existing subscription");
 Check(account.Handle("/v1/subscribe?channel="+channel+"&subscribed=0",xml,error)&&xml.find("<subscribed>false</subscribed>")!=std::string::npos,"accept Google's 204 unsubscribe response");
 Check(http.requests.back().method=="DELETE"&&Parameter(http.requests.back().url,"id")=="own-subscription-42"&&http.requests.back().body.empty(),"delete the viewer's actual subscription resource rather than the channel ID");
 n=http.requests.size();Check(account.Handle("/v1/subscribe?channel="+channel+"&subscribed=0",xml,error)&&http.requests.size()==n+1,"already-unsubscribed action is idempotent");
 http.writeStatus=403;Check(!account.Handle("/v1/subscribe?channel="+channel+"&subscribed=1",xml,error)&&xml.empty(),"rejected account write never becomes a successful UI state");
 http.writeStatus=200;http.subscribed=true;http.target="UC0000000000000000000000";n=http.requests.size();Check(!account.Handle("/v1/subscribe?channel="+channel+"&subscribed=0",xml,error)&&http.requests.size()==n+1,"never delete a subscription returned for a different channel");
 Memory readOnly;Account(readOnly,"https://www.googleapis.com/auth/youtube.readonly");AccountHTTP readHTTP;Client reader(readHTTP,readOnly);n=readHTTP.requests.size();Check(!reader.Handle("/v1/subscribe?channel="+channel+"&subscribed=1",xml,error)&&readHTTP.requests.size()==n&&error.find("Reconnect")!=std::string::npos,"read-only sign-ins must reconnect before Subscribe can write");
 Check(account.ImportGoogleConfig("{\"client_id\":\"different-tv-client\"}",error)&&!account.SignedIn()&&own.data["account"].find("own-account-token")==std::string::npos,"changing OAuth app clears the previous account connection");
 using namespace YT360::PlayerLayout;
 Check(KnobX(0,100,20)+10==TimelineLeft&&KnobX(100,100,20)+10==TimelineLeft+TimelineWidth,"seek knob centers exactly on both endpoints");
 Check(MarkerX(50,100)+1==TimelineLeft+TimelineWidth/2,"chapter marks share the actual seek-bar geometry");
 Check(Fraction(-1,100)==0&&Fraction(120,100)==1&&Fraction(12,0)==0&&Fraction((std::numeric_limits<double>::quiet_NaN)(),100)==0,"clamp invalid or out-of-range timeline coordinates");
 std::cout<<count<<" Google setup, subscription and timeline checks passed\n";
}
