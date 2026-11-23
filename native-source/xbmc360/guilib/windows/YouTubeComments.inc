// Read-only comments drawer; playback remains active behind the dialog.
class YouTubeCommentsDialog:public CGUIDialog {
 CFileItemList m_items;std::string m_video;bool m_more,m_reading;unsigned m_line;
public:
 YouTubeCommentsDialog():CGUIDialog(13708,"YouTubeComments.xml"),m_more(false),m_reading(false),m_line(0){}
 YouTubeAsync m_request;
 void Load(bool more){
  if(m_request.Pending()&&more)return;
  if(!more){m_items.Clear();m_video=playing.id;m_more=false;CGUIMessage clear(GUI_MSG_LABEL_BIND,GetID(),70,0,0,&m_items);CGUIDialog::OnMessage(clear);}
  m_reading=false;m_line=0;Prop("jf.commentreading","0");Prop("jf.commentsnotice","");Prop("jf.commentsloading","1");
  m_request.Start("/v1/comments.xml?id="+JF360::Encode(m_video)+(more?"&more=1":""));
 }
 void Finish(TiXmlDocument& doc){
  const TiXmlElement* root=doc.RootElement();m_more=root&&root->Attribute("more")&&std::string(root->Attribute("more"))=="true";
  if(m_items.Size()>=200)m_more=false;
  for(const TiXmlElement* row=root?root->FirstChildElement("comment"):NULL;row&&m_items.Size()<200;row=row->NextSiblingElement("comment")){
   std::string commentId=T(row,"id");bool duplicate=false;for(int i=0;i<m_items.Size();i++)if(m_items.Get(i)->GetProperty("jf.commentid")==commentId){duplicate=true;break;}if(duplicate)continue;
   CFileItemPtr item(new CFileItem(T(row,"author").c_str()));item->SetProperty("jf.commentid",commentId.c_str());item->SetProperty("jf.commentbody",T(row,"text").c_str());item->SetProperty("jf.commentmeta",(T(row,"published")+(T(row,"likes").empty()?"":"   "+T(row,"likes")+" likes")).c_str());m_items.Add(item);
  }
  if(m_items.Size()>=200)m_more=false;
  Prop("jf.commentsmore",m_more?"1":"0");Prop("jf.commentsmorelabel",m_more?"Load more":"No more comments");Prop("jf.commentsnotice",T(root,"notice"));CGUIMessage bind(GUI_MSG_LABEL_BIND,GetID(),70,0,0,&m_items);CGUIDialog::OnMessage(bind);
 }
 virtual void FrameMove(){
  CGUIDialog::FrameMove();
  if(!active||playing.id!=m_video){m_request.Cancel();Close(true);return;}
  TiXmlDocument doc;std::string error;
  if(m_request.Poll(doc,error)){
   Prop("jf.commentsloading","0");if(error.empty()){Finish(doc);if(!m_reading)SET_CONTROL_FOCUS(m_items.Size()?70:72,0);}else{Prop("jf.commentsnotice",error);Prop("jf.commentsmorelabel","Unavailable");m_more=false;}
  }
  CGUIControl* more=const_cast<CGUIControl*>(GetControl(71));if(more)more->SetEnabled(!m_request.Pending()&&m_more);
 }
 virtual bool OnMessage(CGUIMessage& message){
  if(message.GetMessage()==GUI_MSG_WINDOW_DEINIT)m_request.Cancel();
  if(message.GetMessage()==GUI_MSG_WINDOW_INIT){bool result=CGUIDialog::OnMessage(message);CGUIMessage bind(GUI_MSG_LABEL_BIND,GetID(),70,0,0,&m_items);CGUIDialog::OnMessage(bind);SET_CONTROL_FOCUS(m_items.Size()?70:72,0);return result;}
  if(message.GetMessage()==GUI_MSG_CLICKED){
   int id=message.GetSenderId();if(id==72){m_request.Cancel();Close();return true;}if(id==71){if(m_more){Load(true);SET_CONTROL_FOCUS(m_items.Size()?70:72,0);}return true;}
   if(id==70&&message.GetParam1()==ACTION_SELECT_ITEM){CGUIBaseContainer* list=(CGUIBaseContainer*)GetControl(70);int n=list?list->GetSelectedItem():-1;if(n>=0&&n<m_items.Size()){
    CFileItemPtr item=m_items.Get(n);Prop("jf.commentauthor",item->GetLabel().c_str());Prop("jf.commenttext",item->GetProperty("jf.commentbody").c_str());Prop("jf.commentreading","1");m_reading=true;m_line=0;CGUITextBox* body=(CGUITextBox*)GetControl(91);if(body)body->Scroll(0);SET_CONTROL_FOCUS(90,0);
   }return true;}
  }
  return CGUIDialog::OnMessage(message);
 }
 virtual bool OnAction(const CAction& action){
  int id=action.GetID();if(id==ACTION_NAV_BACK||id==ACTION_PREVIOUS_MENU){if(m_reading){m_reading=false;Prop("jf.commentreading","0");SET_CONTROL_FOCUS(70,0);}else{m_request.Cancel();Close();}return true;}
  if(m_reading){CGUITextBox* body=(CGUITextBox*)GetControl(91);unsigned limit=body?body->GetScrollLimit():0;if(id==ACTION_MOVE_DOWN||id==ACTION_MOVE_UP||id==ACTION_PAGE_DOWN||id==ACTION_PAGE_UP){unsigned step=id==ACTION_PAGE_DOWN||id==ACTION_PAGE_UP?8:2;m_line=id==ACTION_MOVE_DOWN||id==ACTION_PAGE_DOWN?min(m_line+step,limit):m_line>step?m_line-step:0;if(body)body->Scroll(m_line);return true;}}
  return CGUIDialog::OnAction(action);
 }
};
void ShowComments(){if(!g_windowManager.GetWindow(13708))g_windowManager.Add(new YouTubeCommentsDialog());YouTubeCommentsDialog* d=(YouTubeCommentsDialog*)g_windowManager.GetWindow(13708);d->Load(false);d->DoModal();}
