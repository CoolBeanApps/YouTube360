// Account actions are only submitted after the viewer selects a control.
bool Client::CanManage() const{
 std::istringstream scopes(m_scope);std::string scope;while(scopes>>scope)if(scope=="https://www.googleapis.com/auth/youtube"||scope=="https://www.googleapis.com/auth/youtube.force-ssl")return SignedIn();return false;
}
static bool SubscriptionID(const std::string& id){return !id.empty()&&id.size()<=160&&id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
static std::string SubscriptionXML(const std::string& channel,const std::string& id,bool signedIn,bool manage){return "<subscription>"+Tag("channel",channel)+Tag("id",id)+Tag("subscribed",id.empty()?"false":"true")+Tag("signedin",signedIn?"true":"false")+Tag("manage",manage?"true":"false")+"</subscription>";}
bool Client::LookupSubscription(const std::string& channel,std::string& id,std::string& error){
 id.clear();V response;if(!API("subscriptions?part=id,snippet&mine=true&forChannelId="+Encode(channel)+"&maxResults=1",response,error))return false;
 const V& items=Get(response,"items");if(!items.is<A>()){error="Google returned no subscription status.";return false;}
 if(items.get<A>().empty())return true;
 const V& row=items.get<A>()[0];std::string target=S(Get(Get(row,"snippet"),"resourceId"),"channelId");
 if(target!=channel||!SubscriptionID(S(row,"id"))){error="Google returned an unexpected channel subscription.";return false;}id=S(row,"id");return true;
}
bool Client::Subscription(const std::string& route,std::string& xml,std::string& error){
 std::string path=route.substr(0,route.find('?')),channel=Parameter(route,"channel"),desired=Parameter(route,"subscribed");
 if(!ChannelID(channel)){error="Select a valid YouTube channel.";return false;}
 bool write=path=="/v1/subscribe";if(path!="/v1/subscription.xml"&&!write){error="Unknown subscription request.";return false;}
 if(write&&desired!="1"&&desired!="0"){error="Invalid subscription action.";return false;}
 if(!SignedIn()){if(write){error="Sign in through Account to subscribe to this channel.";return false;}xml=SubscriptionXML(channel,"",false,false);return true;}
 if(write&&!CanManage()){error="Reconnect your Google account to enable Subscribe.";return false;}
 std::string id;if(!LookupSubscription(channel,id,error))return false;
 if(write&&!CanManage()){error="Reconnect your Google account to enable Subscribe.";return false;}
 if(write){V result;
  if(desired=="1"&&id.empty()){
   O resource,snippet,body;resource["kind"]=V("youtube#channel");resource["channelId"]=V(channel);snippet["resourceId"]=V(resource);body["snippet"]=V(snippet);
   if(!JSONRequest("POST","https://www.googleapis.com/youtube/v3/subscriptions?part=snippet",V(body).serialize(),true,result,error))return false;
   id=S(result,"id");if(!SubscriptionID(id)){error="Google accepted the request but did not confirm a subscription. Check its status again.";return false;}
  }else if(desired=="0"&&!id.empty()){
   if(!JSONRequest("DELETE","https://www.googleapis.com/youtube/v3/subscriptions?id="+Encode(id),"",true,result,error))return false;
   if(m_lastStatus!=204){error="Google did not confirm the unsubscribe action.";return false;}id.clear();
  }
 }
 xml=SubscriptionXML(channel,id,true,CanManage());error.clear();return true;
}
static bool PlaylistID(const std::string& id){return !id.empty()&&id.size()<=160&&id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
static std::string CountText(double n){
 if(!(n>=0&&n<=1000000000000.0))return "";char out[64];
 if(n>=1000000000)std::sprintf(out,n>=10000000000?"%.0fB":"%.1fB",n/1000000000);
 else if(n>=1000000)std::sprintf(out,n>=10000000?"%.0fM":"%.1fM",n/1000000);
 else if(n>=1000)std::sprintf(out,n>=100000?"%.0fK":"%.1fK",n/1000);else std::sprintf(out,"%.0f",n);std::string result=out;size_t zero=result.find(".0");if(zero!=std::string::npos)result.erase(zero,2);return result;
}
bool Client::Votes(const std::string& id,std::string& xml,std::string& e){
 if(!VideoID(id)){e="Invalid video ID.";return false;}
 std::map<std::string,CatalogCache>::iterator cached=m_votesCache.find(id);if(cached!=m_votesCache.end()&&Now()-cached->second.at>=0&&Now()-cached->second.at<900){xml=cached->second.xml;return true;}
 double likes=-1,dislikes=-1;std::string notice;V votes;
 if(Now()<m_dislikeRetryAt)notice="Dislike estimates temporarily unavailable.";
 else if(JSONRequest("GET","https://returnyoutubedislikeapi.com/votes?videoId="+Encode(id),"",false,votes,e)){
  if(S(votes,"id")==id&&!Flag(votes,"deleted",false)){
   if(Get(votes,"likes").is<double>())likes=N(votes,"likes");if(Get(votes,"dislikes").is<double>())dislikes=N(votes,"dislikes");
  }
 }else{if(m_lastStatus==429)m_dislikeRetryAt=Now()+120;notice="Dislike estimates unavailable.";}
 // YouTube is authoritative for likes when the viewer has a configured account.
 if(SignedIn()){
  V official;std::string why;if(API("videos?part=statistics&id="+Encode(id),official,why)){
   const V& rows=Get(official,"items");if(rows.is<A>()&&!rows.get<A>().empty()&&!S(Get(rows.get<A>()[0],"statistics"),"likeCount").empty())likes=N(Get(rows.get<A>()[0],"statistics"),"likeCount");
  }
 }
 std::string rating="none";
 if(CanManage()){
  V result;std::string why;if(API("videos/getRating?id="+Encode(id),result,why)){const V& rows=Get(result,"items");if(rows.is<A>()&&!rows.get<A>().empty()){std::string r=S(rows.get<A>()[0],"rating");if(r=="like"||r=="dislike")rating=r;}}
 }
 if(likes<0&&dislikes<0&&notice.empty())notice="Counts unavailable.";
 xml="<votes>"+Tag("id",id)+Tag("likes",CountText(likes))+Tag("dislikes",CountText(dislikes))+Tag("rating",rating)+Tag("manage",CanManage()?"true":"false")+Tag("notice",notice)+Tag("attribution","Dislike estimates: returnyoutubedislike.com")+"</votes>";
 if(m_votesCache.size()>=40&&m_votesCache.find(id)==m_votesCache.end())m_votesCache.erase(m_votesCache.begin());m_votesCache[id].at=Now()-((likes<0&&dislikes<0)?840:0);m_votesCache[id].xml=xml;e.clear();return true;
}
bool Client::AccountAction(const std::string& route,std::string& xml,std::string& e){
 const std::string path=route.substr(0,route.find('?')),id=Parameter(route,"id");
 if(!VideoID(id)){e="Invalid video ID.";return false;}
 if(path!="/v1/rating"&&path!="/v1/save"&&path!="/v1/playlists.xml"){e="Unknown account action.";return false;}
 if(path=="/v1/rating"){
  std::string rating=Parameter(route,"rating");if(rating!="like"&&rating!="dislike"&&rating!="none"){e="Invalid video rating.";return false;}
 }
 if(path=="/v1/save"&&!PlaylistID(Parameter(route,"playlist"))){e="Select a valid playlist.";return false;}
 if(!CanManage()){e=SignedIn()?"Reconnect your Google account to enable likes and playlist saves.":"Sign in through Account to like, dislike or save a video.";return false;}
 V result;
 if(path=="/v1/playlists.xml"){
  std::string page=Parameter(route,"page");if(page.size()>512||page.find_first_of("\r\n")!=std::string::npos){e="Invalid playlist page.";return false;}
  if(!API("playlists?part=snippet,status&mine=true&maxResults=50"+(page.empty()?"":"&pageToken="+Encode(page)),result,e))return false;
  std::string token=S(result,"nextPageToken");if(token.size()>512)token.clear();xml="<playlists>"+Tag("next",token);const V& rows=Get(result,"items");
  if(rows.is<A>())for(size_t n=0;n<rows.get<A>().size();n++){const V& p=rows.get<A>()[n];if(PlaylistID(S(p,"id")))xml+="<playlist>"+Tag("id",S(p,"id"))+Tag("title",S(Get(p,"snippet"),"title"))+"</playlist>";}
  xml+="</playlists>";return true;
 }
 if(path=="/v1/rating"){
  std::string rating=Parameter(route,"rating");if(!JSONRequest("POST","https://www.googleapis.com/youtube/v3/videos/rate?id="+Encode(id)+"&rating="+rating,"",true,result,e))return false;
  m_votesCache.erase(id);xml="<action><ok>true</ok>"+Tag("rating",rating)+"</action>";return true;
 }
 O resource,snippet,body;resource["kind"]=V("youtube#video");resource["videoId"]=V(id);snippet["playlistId"]=V(Parameter(route,"playlist"));snippet["resourceId"]=V(resource);body["snippet"]=V(snippet);
 if(!JSONRequest("POST","https://www.googleapis.com/youtube/v3/playlistItems?part=snippet",V(body).serialize(),true,result,e))return false;
 xml="<action><ok>true</ok><saved>true</saved></action>";return true;
}
