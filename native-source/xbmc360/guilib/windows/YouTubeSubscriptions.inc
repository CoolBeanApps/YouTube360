// Channel subscription requests run outside the UI/render thread.
YouTubeAsync subscriptionRequest;
std::string subscriptionChannel,subscriptionRequestChannel,subscriptionReturnPath;
bool subscriptionKnown=false,subscriptionSubscribed=false,subscriptionSignedIn=false,subscriptionManage=false,subscriptionWrite=false;
void OpenChannelSubscription(const std::string& channel){
 subscriptionChannel=channel;subscriptionRequestChannel=channel;subscriptionKnown=false;subscriptionWrite=false;
 Prop("jf.subscribelabel","Subscribe");Prop("jf.subscriptionnotice","");Prop("jf.subscriptionloading","1");
 subscriptionRequest.Start("/v1/subscription.xml?channel="+JF360::Encode(channel));
}
void CloseChannelSubscription(){subscriptionRequest.Cancel();subscriptionChannel.clear();Prop("jf.subscriptionloading","0");}
void PollChannelSubscription(){
 TiXmlDocument doc;std::string error;
 if(subscriptionRequest.Poll(doc,error)&&!subscriptionChannel.empty()&&subscriptionChannel==subscriptionRequestChannel){
  if(!error.empty()){subscriptionKnown=false;Prop("jf.subscribelabel","Try again");Prop("jf.subscriptionnotice",error);}
  else if(T(doc.RootElement(),"channel")==subscriptionChannel){
   subscriptionKnown=true;subscriptionSubscribed=T(doc.RootElement(),"subscribed")=="true";subscriptionSignedIn=T(doc.RootElement(),"signedin")=="true";subscriptionManage=T(doc.RootElement(),"manage")=="true";
   Prop("jf.subscribelabel",!subscriptionSignedIn?"Sign in to subscribe":!subscriptionManage?"Reconnect to subscribe":subscriptionSubscribed?"Subscribed":"Subscribe");
   Prop("jf.subscriptionnotice",subscriptionWrite?(subscriptionSubscribed?"Subscribed":"Subscription removed"):subscriptionSubscribed?"Press A on Subscribed to unsubscribe.":"");
  }
 }
 bool busy=subscriptionRequest.Pending();Prop("jf.subscriptionloading",busy?"1":"0");CGUIWindowHome* w=HomeWindow();if(w){CGUIControl* c=const_cast<CGUIControl*>(w->GetControl(651));if(c)c->SetEnabled(true);}
}
void ChannelSubscriptionClick(){
 if(subscriptionChannel.empty()||subscriptionRequest.Pending())return;
 if(!subscriptionKnown){OpenChannelSubscription(subscriptionChannel);return;}
 if(!subscriptionSignedIn||!subscriptionManage){subscriptionReturnPath="jellyfin://channel/"+subscriptionChannel+"/";CGUIWindowHome* w=HomeWindow();if(w)w->Connect();if(subscriptionSignedIn&&!subscriptionManage)YT360Native::SignIn();return;}
 subscriptionWrite=true;subscriptionRequestChannel=subscriptionChannel;
 Prop("jf.subscribelabel",subscriptionSubscribed?"Unsubscribing...":"Subscribing...");Prop("jf.subscriptionnotice","");
 subscriptionRequest.Start("/v1/subscribe?channel="+JF360::Encode(subscriptionChannel)+"&subscribed="+(subscriptionSubscribed?"0":"1"));
}
