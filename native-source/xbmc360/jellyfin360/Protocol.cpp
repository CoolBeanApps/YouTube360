// Jellyfin360 native client additions. GPL-2.0-or-later.
#include "Protocol.h"
#include "youtube360/YouTubeClient.h"
#include "guilib/tinyxml/tinyxml.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <cctype>

namespace JF360 {
static std::string Text(const TiXmlElement* parent, const char* name) {
  const TiXmlElement* child = parent->FirstChildElement(name);
  return child && child->GetText() ? child->GetText() : "";
}
static bool Starts(const std::string& value, const std::string& prefix) {
  return value.compare(0, prefix.size(), prefix) == 0;
}
std::string Encode(const std::string& value) {
  static const char* hex = "0123456789ABCDEF";
  std::string result;
  for (size_t i=0; i<value.size(); ++i) {
    unsigned char c = (unsigned char)value[i];
    if ((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~') result += (char)c;
    else { result += '%'; result += hex[c>>4]; result += hex[c&15]; }
  }
  return result;
}
std::string SuggestBridge(const std::string& server) {
  size_t begin=server.find("://");begin=begin==std::string::npos?0:begin+3;
  size_t end=server.find_first_of("/?#",begin);
  std::string host=server.substr(begin,end==std::string::npos?end:end-begin);
  if (host.empty()||host.find_first_of(" @\\\r\n\t")!=std::string::npos) return "";
  if (host[0]=='[') {
    size_t close=host.find(']');if (close==std::string::npos) return "";
    host.resize(close+1);
  } else {
    size_t port=host.find(':');if (port!=std::string::npos) host.resize(port);
  }
  return host.empty()?"":"http://"+host+":8097";
}
std::string SetupBody(const Config& config, const std::string& pairing, const std::string& password) {
  return "server="+Encode(config.server)+"&bridge="+Encode(config.bridge)+
    "&pairing="+Encode(pairing)+"&username="+Encode(config.username)+"&password="+Encode(password);
}
std::string Redact(const std::string& input) {
  std::string s=YT360::RedactMediaURLs(input);const char* keys[]={"key=","api_key=","access_token=","token=","pairing=","password=","pw=","client_secret=","refresh_token=","device_code=","sig=","signature="};
  for(int k=0;k<12;k++){size_t pos=0;for(;;){std::string lower=s;for(size_t n=0;n<lower.size();n++)lower[n]=(char)std::tolower((unsigned char)lower[n]);pos=lower.find(keys[k],pos);if(pos==std::string::npos)break;size_t at=pos+std::strlen(keys[k]);char quote=at<s.size()&&(s[at]=='\"'||s[at]=='\'')?s[at++]:0;size_t end=quote?s.find(quote,at):s.find_first_of("& \r\n\t\"'<>|",at);if(end==std::string::npos)end=s.size();s.replace(at,end-at,"[redacted]");pos=at+10;}}
  return s;
}
static int Hex(char c) {
  if (c>='0'&&c<='9') return c-'0';
  if (c>='a'&&c<='f') return c-'a'+10;
  if (c>='A'&&c<='F') return c-'A'+10;
  return -1;
}
static std::string Decode(const std::string& s) {
  std::string out;
  for (size_t i=0;i<s.size();++i) {
    if (s[i]=='%'&&i+2<s.size()&&Hex(s[i+1])>=0&&Hex(s[i+2])>=0) {
      out+=(char)((Hex(s[i+1])<<4)|Hex(s[i+2]));i+=2;
    } else out += s[i]=='+' ? ' ' : s[i];
  }
  return out;
}
std::string Query(const std::string& url, const std::string& name) {
  size_t begin=url.find('?');
  if (begin==std::string::npos) return "";
  ++begin;
  while (begin<url.size()) {
    size_t end=url.find('&',begin);
    if (end==std::string::npos) end=url.size();
    size_t eq=url.find('=',begin);
    if (eq<end&&Decode(url.substr(begin,eq-begin))==name) return Decode(url.substr(eq+1,end-eq-1));
    begin=end+1;
  }
  return "";
}
bool ParseConfig(const std::string& xml, Config& result, std::string& error) {
  if (xml.size()>16384 || xml.find("<!DOCTYPE")!=std::string::npos || xml.find("<!ENTITY")!=std::string::npos) {
    error="Invalid or oversized connection configuration"; return false;
  }
  TiXmlDocument doc;doc.Parse(xml.c_str());
  const TiXmlElement* root=doc.RootElement();
  if (doc.Error()||!root||std::strcmp(root->Value(),"jellyfin360")) { error="Invalid jellyfin360.xml";return false; }
  Config value;value.bridge=Text(root,"bridge");value.key=Text(root,"key");
  value.server=Text(root,"server");value.username=Text(root,"username");
  while (!value.bridge.empty()&&value.bridge[value.bridge.size()-1]=='/') value.bridge.resize(value.bridge.size()-1);
  if (!Starts(value.bridge,"http://")||value.bridge.size()<9||value.bridge.find_first_of("\r\n\t @?#\\")!=std::string::npos) {
    error="Use the bridge's HTTP LAN address, including port 8098";return false;
  }
  if (value.key.size()<16||value.key.size()>256||Starts(value.key,"CHANGE_")||value.key.find_first_of("\r\n\t ")!=std::string::npos) { error="Choose Connect to server to pair Jellyfin";return false; }
  result=value;return true;
}
bool ParseDirectory(const std::string& xml, const Config& config,
                    std::vector<Item>& items, std::string& error) {
  if (xml.size()>2*1024*1024||xml.find("<!DOCTYPE")!=std::string::npos||xml.find("<!ENTITY")!=std::string::npos) {
    error="Oversized or invalid directory response";return false;
  }
  TiXmlDocument doc;doc.Parse(xml.c_str());
  const TiXmlElement* root=doc.RootElement();
  if (doc.Error()||!root||std::strcmp(root->Value(),"directory")) {error="Bridge returned invalid directory XML";return false;}
  if (!root->Attribute("version")||std::strcmp(root->Attribute("version"),"1")) {error="Unsupported bridge protocol version";return false;}
  std::vector<Item> parsed;
  for (const TiXmlElement* e=root->FirstChildElement("item");e;e=e->NextSiblingElement("item")) {
    if (parsed.size()>=200) {error="Too many directory items";return false;}
    Item i;i.label=Text(e,"label");i.path=Text(e,"path");i.thumb=Text(e,"thumb");i.plot=Text(e,"plot");
    i.title=Text(e,"title");i.runtime=Text(e,"runtime");i.id=Text(e,"id");i.type=Text(e,"type");i.backdrop=Text(e,"backdrop");
    i.resume=Text(e,"resume");i.rating=Text(e,"rating");i.genres=Text(e,"genres");i.credits=Text(e,"credits");i.series=Text(e,"series");i.episodeTitle=Text(e,"episodetitle");
    i.folder=e->Attribute("folder")&&std::strcmp(e->Attribute("folder"),"true")==0;
    i.year=std::atoi(Text(e,"year").c_str());i.season=std::atoi(Text(e,"season").c_str());
    i.episode=std::atoi(Text(e,"episode").c_str());i.playcount=std::atoi(Text(e,"playcount").c_str());
    if (i.label.empty()||i.path.empty()||i.path.size()>4096||i.label.size()>4096) {error="A directory item is incomplete";return false;}
    if (!(i.folder?Starts(i.path,"jellyfin://"):Starts(i.path,config.bridge+"/v1/stream/"))) {error="Item URL is outside the configured bridge";return false;}
    if (!i.thumb.empty()&&!YT360::ImageURL(i.thumb)) {error="Image URL is outside the configured bridge";return false;}
    if (!i.backdrop.empty()&&!YT360::ImageURL(i.backdrop)) {error="Backdrop URL is outside the bridge";return false;}
    parsed.push_back(i);
  }
  items.swap(parsed);return true;
}
std::string ListingUrl(const Config& config, const std::string& path) {
  return config.bridge+"/v1/list.xml?key="+Encode(config.key)+"&path="+Encode(path);
}
std::string EventUrl(const Config& config, const std::string& session,
                     const std::string& state, double seconds, bool paused) {
  if (seconds<0||seconds!=seconds||seconds>604800) seconds=0;
  std::ostringstream number;number.setf(std::ios::fixed);number.precision(3);number<<seconds;
  return config.bridge+"/v1/event?key="+Encode(config.key)+"&session="+Encode(session)+
    "&state="+Encode(state)+"&seconds="+number.str()+"&paused="+(paused?"1":"0");
}
}
