// Public, read-only catalog operations. Included inside namespace YT360.
static const V& FindObject(const V& value,const char* key,unsigned depth=0){
 if(depth>36)return empty;
 if(value.is<O>()){
  const V& direct=Get(value,key);if(!direct.is<picojson::null>())return direct;
  for(O::const_iterator i=value.get<O>().begin();i!=value.get<O>().end();i++){const V& found=FindObject(i->second,key,depth+1);if(!found.is<picojson::null>())return found;}
 }else if(value.is<A>())for(size_t n=0;n<value.get<A>().size();n++){const V& found=FindObject(value.get<A>()[n],key,depth+1);if(!found.is<picojson::null>())return found;}
 return empty;
}
bool ChannelID(const std::string& id){return id.size()==24&&id.compare(0,2,"UC")==0&&id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
static void CollectChannels(const V& data,std::vector<Channel>& channels,unsigned depth=0){
 if(depth>36||channels.size()>=40)return;
 if(data.is<O>()){
  if(Get(data,"adSlotRenderer").is<O>()||Get(data,"inFeedAdLayoutRenderer").is<O>())return;
  const V& row=Get(data,"channelRenderer");const V& lockup=Get(data,"lockupViewModel");Channel c;
  if(row.is<O>()){c.id=S(row,"channelId");c.title=Text(Get(row,"title"));c.description=Text(Get(row,"descriptionSnippet"));c.thumb=Thumbnail(row);c.subscribers=Text(Get(row,"subscriberCountText"));}
  else if(S(lockup,"contentType")=="LOCKUP_CONTENT_TYPE_CHANNEL"){
   c.id=S(lockup,"contentId");const V& meta=Get(Get(lockup,"metadata"),"lockupMetadataViewModel");c.title=S(Get(meta,"title"),"content");
   const V& avatar=FindObject(lockup,"sources");if(avatar.is<A>())for(size_t n=0;n<avatar.get<A>().size();n++){std::string u=ImageCandidate(S(avatar.get<A>()[n],"url"));if(!u.empty())c.thumb=u;}
  }
  if(ChannelID(c.id)&&!c.title.empty()){
   for(size_t n=0;n<channels.size();n++)if(channels[n].id==c.id)return;
   channels.push_back(c);return;
  }
  for(O::const_iterator i=data.get<O>().begin();i!=data.get<O>().end();i++)CollectChannels(i->second,channels,depth+1);
 }else if(data.is<A>())for(size_t n=0;n<data.get<A>().size();n++)CollectChannels(data.get<A>()[n],channels,depth+1);
}
bool Client::SearchChannels(const std::string& query,std::string& xml,std::string& e){
 std::vector<std::string> headers;headers.push_back("User-Agent: Mozilla/5.0");
 Reply page=m_http.Send("GET","https://www.youtube.com/results?search_query="+Encode(query)+"&sp="+Encode("EgIQAg=="),"",headers);
 if(!page.error.empty()){e=page.error;return false;}if(page.status!=200){e="Channel search returned HTTP "+Num(page.status);return false;}
 V data;if(!InitialJSON(page.body,data,e))return false;std::vector<Channel> rows;CollectChannels(data,rows);
 xml="<directory version=\"1\" layout=\"landscape\" title=\"Channels\">";
 for(size_t n=0;n<rows.size();n++){
  const Channel& c=rows[n];xml+="<item folder=\"true\">"+Tag("id",c.id)+Tag("label",c.title)+Tag("title",c.title)+Tag("type","Channel")+Tag("path","jellyfin://channel/"+c.id+"/")+Tag("thumb",c.thumb)+Tag("plot",c.description)+Tag("credits",c.subscribers)+"</item>";
 }
 xml+="</directory>";return true;
}
bool Client::ChannelPage(const std::string& id,std::string& xml,std::string& e){
 if(!ChannelID(id)){e="This channel address is invalid.";return false;}
 std::vector<std::string> headers;headers.push_back("User-Agent: Mozilla/5.0");
 Reply page=m_http.Send("GET","https://www.youtube.com/channel/"+id+"/videos","",headers);
 if(!page.error.empty()){e=page.error;return false;}if(page.status!=200){e="The channel returned HTTP "+Num(page.status);return false;}
 V data;if(!InitialJSON(page.body,data,e))return false;
 const V& meta=Get(Get(data,"metadata"),"channelMetadataRenderer");std::string title=S(meta,"title"),description=S(meta,"description"),thumb=Thumbnail(meta);if(thumb.empty())thumb=Thumbnail(Get(meta,"avatar"));
 if(title.empty())title="Channel";
 std::vector<Video> videos;const V& tabs=Get(FindObject(data,"twoColumnBrowseResultsRenderer"),"tabs");bool selected=false;
 if(tabs.is<A>())for(size_t n=0;n<tabs.get<A>().size();n++){
  const V& tab=Get(tabs.get<A>()[n],"tabRenderer");if(Flag(tab,"selected",false)){Collect(Get(tab,"content"),videos,0);selected=true;break;}
 }
 if(!selected)Collect(Get(data,"contents"),videos,0);
 xml=Directory(videos,title);size_t at=xml.find('>');
 xml.insert(at," channel=\""+Escape(id)+"\" avatar=\""+Escape(thumb)+"\" description=\""+Escape(description.substr(0,1400))+"\"");return true;
}
static std::string CommentToken(const V& data,bool scoped=false,unsigned depth=0){
 if(depth>40)return "";
 if(data.is<O>()){
  if(Get(data,"commentRepliesRenderer").is<O>())return "";
  std::string target=S(data,"targetId"),section=S(data,"sectionIdentifier");if(target.find("comments")!=std::string::npos||section=="comment-item-section")scoped=true;
  const V& item=Get(data,"continuationItemRenderer");
  if(scoped&&item.is<O>()){
   std::string token=S(FindObject(item,"continuationCommand"),"token");if(!token.empty()&&token.size()<16384)return token;
  }
  for(O::const_iterator i=data.get<O>().begin();i!=data.get<O>().end();i++){std::string result=CommentToken(i->second,scoped,depth+1);if(!result.empty())return result;}
 }else if(data.is<A>())for(size_t n=0;n<data.get<A>().size();n++){std::string result=CommentToken(data.get<A>()[n],scoped,depth+1);if(!result.empty())return result;}
 return "";
}
static void CollectComments(const V& data,std::vector<Comment>& out,unsigned depth=0){
 if(depth>40||out.size()>=40)return;
 if(data.is<O>()){
  Comment c;const V& old=Get(data,"commentRenderer");const V& modern=Get(data,"commentEntityPayload");
  if(old.is<O>()){
   c.id=S(old,"commentId");c.author=Text(Get(old,"authorText"));c.text=Text(Get(old,"contentText"));c.published=Text(Get(old,"publishedTimeText"));c.likes=Text(Get(old,"voteCount"));c.thumb=Thumbnail(Get(old,"authorThumbnail"));
  }else if(modern.is<O>()){
   const V& p=Get(modern,"properties");const V& author=Get(modern,"author");c.id=S(p,"commentId");c.text=S(Get(p,"content"),"content");c.published=S(p,"publishedTime");c.author=S(author,"displayName");c.thumb=S(author,"avatarThumbnailUrl");c.likes=S(Get(modern,"toolbar"),"likeCountNotliked");
  }
  if(!c.id.empty()&&!c.text.empty()){
   if(c.id.size()>256||c.text.size()>16000)return;
   for(size_t n=0;n<out.size();n++)if(out[n].id==c.id)return;
   c.thumb=ImageCandidate(c.thumb);
   c.text=c.text.substr(0,10000);c.author=c.author.substr(0,200);out.push_back(c);return;
  }
  for(O::const_iterator i=data.get<O>().begin();i!=data.get<O>().end();i++)CollectComments(i->second,out,depth+1);
 }else if(data.is<A>())for(size_t n=0;n<data.get<A>().size();n++)CollectComments(data.get<A>()[n],out,depth+1);
}
bool Client::Comments(const std::string& route,std::string& xml,std::string& e){
 std::string id=Parameter(route,"id"),token;bool more=Parameter(route,"more")=="1";if(!VideoID(id)){e="Invalid video for comments.";return false;}
 if(more){std::map<std::string,std::string>::iterator saved=m_commentTokens.find(id);if(saved!=m_commentTokens.end())token=saved->second;}
 std::vector<Comment> comments;std::string notice;V data;
 if(!more){
  std::vector<std::string> h;h.push_back("User-Agent: Mozilla/5.0");Reply page=m_http.Send("GET","https://www.youtube.com/watch?v="+id+"&hl=en","",h);
  if(!page.error.empty()){e=page.error;return false;}if(page.status!=200){e="Comments returned HTTP "+Num(page.status);return false;}
  if(!InitialJSON(page.body,data,e))return false;
  token=CommentToken(data);CollectComments(data,comments);
 }
 if(!token.empty()){
  O client;client["clientName"]=V("WEB");client["clientVersion"]=V("2.20260708.00.00");client["hl"]=V("en");client["gl"]=V("US");O context;context["client"]=V(client);O request;request["context"]=V(context);request["continuation"]=V(token);
  if(!JSONRequest("POST","https://www.youtube.com/youtubei/v1/next?prettyPrint=false",V(request).serialize(),false,data,e))return false;
  CollectComments(data,comments);std::string next=CommentToken(data,true);if(next==token)next.clear();token=next;
 }
 if(m_commentTokens.size()>=8&&m_commentTokens.find(id)==m_commentTokens.end())m_commentTokens.erase(m_commentTokens.begin());
 m_commentTokens[id]=token;if(comments.empty())notice=more?"No more comments.":"Comments are disabled or unavailable for this video.";
 xml="<comments more=\""+std::string(token.empty()?"false":"true")+"\">"+Tag("notice",notice);
 for(size_t n=0;n<comments.size();n++){const Comment& c=comments[n];xml+="<comment>"+Tag("id",c.id)+Tag("author",c.author)+Tag("text",c.text)+Tag("published",c.published)+Tag("likes",c.likes)+Tag("thumb",c.thumb)+"</comment>";}
 xml+="</comments>";return true;
}
bool Client::Library(std::string& xml,std::string& e){
 const char* names[]={"history","playlists","liked","subscriptions"};const char* titles[]={"Watch history","Playlists","Liked videos","Subscriptions"};xml="<library>";
 for(int n=0;n<4;n++){
  std::string listing,notice,error;
  if(n&&!SignedIn()){notice="Sign in to view your "+std::string(titles[n])+".";listing=Directory(std::vector<Video>(),titles[n]);}
  else if(!Handle("/v1/list.xml?path="+Encode(std::string("jellyfin://")+names[n]+"/"),listing,error)){notice=error;listing=Directory(std::vector<Video>(),titles[n]);}
  xml+="<section id=\""+std::string(names[n])+"\">"+Tag("notice",notice)+listing+"</section>";
 }
 xml+="</library>";e.clear();return true;
}
bool Client::Category(const std::string& category,std::string& xml,std::string& e){
 const char* ids[]={"music","gaming","news","live"};int kind=-1;for(int n=0;n<4;n++)if(category==ids[n])kind=n;
 if(kind<0){e="Unknown browse category.";return false;}
 CatalogCache& cached=m_categoryCache[category];if(!cached.xml.empty()&&Now()-cached.at>=0&&Now()-cached.at<600){xml=cached.xml;return true;}
 const char* headings[]={"Music","Gaming","News","Live"};
 const char* titles[][4]={{"Popular music","Music videos","Live performances","New releases"},{"Popular gaming","New games","Gameplay","Gaming guides"},{"Top stories","World news","Technology","Local news"},{"Live now","Live music","Live gaming","Live news"}};
 const char* queries[][4]={{"popular music","official music videos","live music performances","new music releases"},{"popular gaming","new game trailers","gaming gameplay","gaming guides"},{"latest news","world news","technology news","Louisiana news"},{"live now","music live stream","gaming live stream","news live stream"}};
 const char* sections[]={"movies","resume","shows","nextup"};std::string result="<home category=\""+category+"\" title=\""+headings[kind]+"\">";bool any=false;std::string failure;
 for(int row=0;row<4;row++){
  std::vector<Video> videos;std::string why;if(!Search(queries[kind][row],videos,why)){if(failure.empty())failure=why;}
  if(!videos.empty())any=true;
  result+="<section id=\""+std::string(sections[row])+"\" title=\""+titles[kind][row]+"\">"+Directory(videos,titles[kind][row])+"</section>";
 }
 result+="</home>";if(!any){e=failure.empty()?"No videos were returned for this category.":failure;return false;}
 cached.xml=result;cached.at=Now();xml=result;e.clear();return true;
}
