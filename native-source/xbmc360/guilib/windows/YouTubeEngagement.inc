YouTubeAsync votesRequest,actionRequest;
std::string votesVideo,actionVideo,ownRating="none";bool ratingPinned=false;
enum EngagementOperation {NoEngagement,RatingEngagement,PlaylistEngagement,SaveEngagement};
EngagementOperation engagementOperation=NoEngagement;DWORD actionNoticeUntil=0;
void FetchVotes(){if(!votesVideo.empty())votesRequest.Start("/v1/votes.xml?id="+JF360::Encode(votesVideo));}
void EngagementClick(int control){
 if(!active)return;
 if(actionRequest.Pending()){Prop("jf.actionnotice","Please wait for the current action.");actionNoticeUntil=GetTickCount()+4000;return;}
 actionVideo=playing.id;Prop("jf.actionnotice","");
 if(control==10){engagementOperation=PlaylistEngagement;actionRequest.Start("/v1/playlists.xml?id="+JF360::Encode(actionVideo));return;}
 std::string rating=control==8?"like":"dislike";if(ownRating==rating)rating="none";
 engagementOperation=RatingEngagement;actionRequest.Start("/v1/rating?id="+JF360::Encode(actionVideo)+"&rating="+rating);
}
void PollEngagement(){
 if(active&&votesVideo!=playing.id){
  votesVideo=playing.id;ownRating="none";ratingPinned=false;Prop("jf.likecount","");Prop("jf.dislikecount","");Prop("jf.votesfooter","Estimates: returnyoutubedislike.com");Prop("jf.ownrating",ownRating);Prop("jf.actionnotice","");FetchVotes();
 }else if(!active&&!changing&&!votesVideo.empty()){votesRequest.Cancel();votesVideo.clear();}
 TiXmlDocument doc;std::string error;
 if(votesRequest.Poll(doc,error)&&error.empty()&&T(doc.RootElement(),"id")==votesVideo){
  Prop("jf.likecount",T(doc.RootElement(),"likes"));Prop("jf.dislikecount",T(doc.RootElement(),"dislikes"));
  if(!ratingPinned)ownRating=T(doc.RootElement(),"rating");Prop("jf.ownrating",ownRating);Prop("jf.votesnotice",T(doc.RootElement(),"notice"));Prop("jf.votesfooter",T(doc.RootElement(),"notice").empty()?"Estimates: returnyoutubedislike.com":T(doc.RootElement(),"notice")+"  returnyoutubedislike.com");
 }
 if(actionRequest.Poll(doc,error)){
  EngagementOperation operation=engagementOperation;engagementOperation=NoEngagement;
  if(!error.empty()){if(active&&playing.id==actionVideo)JF360::NoticeUI(error);}
  else if(operation==PlaylistEngagement){
   if(!active||playing.id!=actionVideo)return;
   std::vector<std::string> labels,ids;const TiXmlElement* root=doc.RootElement();
   for(const TiXmlElement* p=root?root->FirstChildElement("playlist"):NULL;p;p=p->NextSiblingElement("playlist")){labels.push_back(T(p,"title"));ids.push_back(T(p,"id"));}
   std::string next=T(root,"next");if(!next.empty())labels.push_back("More playlists");
   if(labels.empty()){JF360::NoticeUI("No editable playlists were returned.","Create a playlist in YouTube, then choose Save again.");return;}
   int chosen=Select("Save to playlist",labels);
   if(chosen>=0&&chosen<(int)ids.size()){engagementOperation=SaveEngagement;actionRequest.Start("/v1/save?id="+JF360::Encode(actionVideo)+"&playlist="+JF360::Encode(ids[chosen]));}
   else if(chosen==(int)ids.size()&&!next.empty()){engagementOperation=PlaylistEngagement;actionRequest.Start("/v1/playlists.xml?id="+JF360::Encode(actionVideo)+"&page="+JF360::Encode(next));}
  }else if(T(doc.RootElement(),"ok")=="true"&&active&&playing.id==actionVideo){
   if(operation==RatingEngagement){ownRating=T(doc.RootElement(),"rating");ratingPinned=true;Prop("jf.ownrating",ownRating);FetchVotes();Prop("jf.actionnotice","Rating saved");}
   else Prop("jf.actionnotice","Saved to playlist");actionNoticeUntil=GetTickCount()+5000;
  }
 }
 if(actionNoticeUntil&&(LONG)(GetTickCount()-actionNoticeUntil)>=0){Prop("jf.actionnotice","");actionNoticeUntil=0;}
 Prop("jf.actionloading",(actionRequest.Pending()||votesRequest.Pending())?"1":"0");
}
