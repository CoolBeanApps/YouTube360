// Extract stream transforms without interpreting a full JavaScript AST on Xbox.
// The filtering/transform-discovery approach follows MIT-licensed yt-dlp/ejs.
#include "PlayerSource.h"
#include <vector>
#include <cctype>
namespace YT360 {
namespace {
struct Token {unsigned first,last;int kind,match;Token(unsigned a,unsigned b,int k):first(a),last(b),kind(k),match(-1){}};
struct Reader {
 const std::string& s;std::vector<Token> t;std::string error;
 Reader(const std::string& source):s(source){}
 bool Is(int n,const char* text) const{return n>=0&&n<(int)t.size()&&s.compare(t[n].first,t[n].last-t[n].first,text)==0;}
 bool Word(unsigned char c) const{return std::isalnum(c)||c=='_'||c=='$'||c>=128;}
 std::string Text(int n) const{return s.substr(t[n].first,t[n].last-t[n].first);}
 int After(int n) const{return n>=0&&n<(int)t.size()&&t[n].match>n?t[n].match+1:n+1;}
 bool Lex(){
  std::vector<int> stack;bool regex=true;unsigned p=0;
  while(p<s.size()){
   unsigned char c=s[p];if(std::isspace(c)){p++;continue;}
   if(c=='/'&&p+1<s.size()&&s[p+1]=='/'){p+=2;while(p<s.size()&&s[p]!='\n')p++;continue;}
   if(c=='/'&&p+1<s.size()&&s[p+1]=='*'){size_t end=s.find("*/",p+2);if(end==std::string::npos){error="Unterminated player comment";return false;}p=(unsigned)end+2;continue;}
   unsigned start=p;int kind=5;
   if(c=='\''||c=='"'){
    kind=3;p++;bool closed=false;while(p<s.size()){char q=s[p++];if(q=='\\'){if(p<s.size())p++;}else if(q==c){closed=true;break;}}
    if(!closed){error="Unterminated player string";return false;}
   }else if(c=='/'&&regex){
    kind=4;p++;bool inClass=false,closed=false;while(p<s.size()){char q=s[p++];if(q=='\\'){if(p<s.size())p++;}else if(q=='[')inClass=true;else if(q==']')inClass=false;else if(q=='/'&&!inClass){closed=true;break;}else if(q=='\n'||q=='\r')break;}
    if(!closed){error="Unsupported player regular expression";return false;}while(p<s.size()&&Word((unsigned char)s[p]))p++;
   }else if(c=='`'){error="This player needs a newer JavaScript syntax engine";return false;}
   else if(std::isdigit(c)||(c=='.'&&p+1<s.size()&&std::isdigit((unsigned char)s[p+1]))){kind=2;p++;while(p<s.size()&&(Word((unsigned char)s[p])||s[p]=='.'||((s[p]=='+'||s[p]=='-')&&(s[p-1]=='e'||s[p-1]=='E'))))p++;}
   else if(Word(c)){kind=1;p++;while(p<s.size()&&Word((unsigned char)s[p]))p++;}
   else {
    p++;if(p<s.size()){
     std::string pair=s.substr(start,2);const char* doubles[]={"==","!=","<=",">=","++","--","&&","||","+=","-=","*=","/=","%=","<<",">>","&=","|=","^="};
     for(unsigned n=0;n<sizeof(doubles)/sizeof(doubles[0]);n++)if(pair==doubles[n]){p++;if(p<s.size()&&s[p]=='='&&(pair=="=="||pair=="!="||pair=="<<"||pair==">>"))p++;else if(pair==">>"&&p<s.size()&&s[p]=='>'){p++;if(p<s.size()&&s[p]=='=')p++;}break;}
    }
   }
   int n=(int)t.size();t.push_back(Token(start,p,kind));if(t.size()>1500000){error="Player token limit exceeded";return false;}
   if(kind==5&&(Is(n,"(")||Is(n,"[")||Is(n,"{"))){stack.push_back(n);if(stack.size()>512){error="Player nesting limit exceeded";return false;}}
   if(kind==5&&(Is(n,")")||Is(n,"]")||Is(n,"}"))){
    if(stack.empty()){error="Unbalanced player source";return false;}int open=stack.back();stack.pop_back();if((Is(n,")")&&!Is(open,"("))||(Is(n,"]")&&!Is(open,"["))||(Is(n,"}")&&!Is(open,"{"))){error="Mismatched player delimiters";return false;}t[n].match=open;t[open].match=n;
   }
   if(kind==3||kind==4||kind==2)regex=false;
   else if(kind==1)regex=Is(n,"return")||Is(n,"throw")||Is(n,"case")||Is(n,"delete")||Is(n,"void")||Is(n,"typeof")||Is(n,"in")||Is(n,"instanceof")||Is(n,"new")||Is(n,"else");
   else if(Is(n,")")){int open=t[n].match;regex=Is(open-1,"if")||Is(open-1,"while")||Is(open-1,"for")||Is(open-1,"with")||Is(open-1,"catch")||Is(open-1,"switch");}
   else regex=!(Is(n,"]")||Is(n,"}")||Is(n,"++")||Is(n,"--")||Is(n,"."));
  }
  if(!stack.empty()){error="Incomplete player source";return false;}return true;
 }
 int Statement(int start,int limit,unsigned depth=0) const {
  if(start>=limit||depth>128)return limit;
  if(Is(start,"{"))return After(start);
  if(Is(start,"function")){int n=start+1;while(n<limit&&!Is(n,"("))n++;n=After(n);return n<limit&&Is(n,"{")?After(n):limit;}
  if(Is(start,"if")){int n=After(start+1);n=Statement(n,limit,depth+1);if(Is(n,"else"))n=Statement(n+1,limit,depth+1);return n;}
  if(Is(start,"for")||Is(start,"while")||Is(start,"with")||Is(start,"switch"))return Statement(After(start+1),limit,depth+1);
  if(Is(start,"do")){int n=Statement(start+1,limit,depth+1);if(Is(n,"while"))n=After(n+1);return Is(n,";")?n+1:n;}
  if(Is(start,"try")){int n=After(start+1);if(Is(n,"catch"))n=After(After(n+1));if(Is(n,"finally"))n=After(n+1);return n;}
  if(start+1<limit&&t[start].kind==1&&Is(start+1,":"))return Statement(start+2,limit,depth+1);
  for(int n=start;n<limit;n=After(n))if(Is(n,";"))return n+1;
  return limit;
 }
 int EndExpression(int first,int end) const {while(end>first&&Is(end-1,";"))end--;return end;}
 int Assignment(int first,int end) const {
  while(Is(first,"(")&&t[first].match==end-1){first++;end--;}
  int equal=-1;
  for(int n=first;n<end;n=After(n)){if(Is(n,",")||Is(n,"?"))return -1;if(Is(n,"=")||Is(n,"+=")||Is(n,"-=")||Is(n,"*=")||Is(n,"/=")||Is(n,"|=")||Is(n,"&=")||Is(n,"^=")){if(equal<0)equal=n;}}
  return equal;
 }
 bool Keep(int first,int end) const {
  if(Is(first,"var")||Is(first,"function")||Is(first,"if")||Is(first,"for")||Is(first,"while")||Is(first,"switch")||Is(first,"try")||Is(first,"do")||Is(first,"throw")||Is(first,"return"))return true;
  end=EndExpression(first,end);while(Is(first,"(")&&t[first].match==end-1){first++;end--;}
  return end==first+1||Assignment(first,end)>=0;
 }
 bool Literal(int n,const char* value) const {std::string x=Text(n);return t[n].kind==3&&x.size()==std::string(value).size()+2&&x.substr(1,x.size()-2)==value;}
 int FunctionBody(int fn,int end) const {int n=fn+1;if(n<end&&t[n].kind==1)n++;if(!Is(n,"("))return -1;n=After(n);return n<end&&Is(n,"{")?n:-1;}
 bool Relevant(int fn,int end) const {
  int body=FunctionBody(fn,end);if(body<0)return false;int limit=t[body].match;
  for(int a=body+1;a<limit;){int b=Statement(a,limit);if(b<=a)return false;int e=EndExpression(a,b);
   if(Assignment(a,e)<0)for(int n=a;n<e;n=After(n))if(Is(n,"(")&&t[n].match==e-1&&n+5==e&&Literal(n+1,"alr")&&Is(n+2,",")&&Literal(n+3,"yes"))return true;
   a=b;
  }
  return false;
 }
 void Names(int first,int end,std::vector<std::string>& out) const {
  if(Is(first,"function")&&first+1<end&&t[first+1].kind==1&&Relevant(first,end)){out.push_back(Text(first+1));return;}
  if(Is(first,"var")){
   int a=first+1;
   for(int n=a;n<=end;n=n<end?After(n):n+1)if(n==end||Is(n,",")||Is(n,";")){
    int equal=Assignment(a,n);if(equal>=0&&Is(equal+1,"function")&&Relevant(equal+1,n))out.push_back(s.substr(t[a].first,t[equal].first-t[a].first));a=n+1;
   }
  }else {int equal=Assignment(first,EndExpression(first,end));if(equal>=0&&Is(equal+1,"function")&&Relevant(equal+1,end))out.push_back(s.substr(t[first].first,t[equal].first-t[first].first));}
 }
};
}
bool PreparePlayerSource(const std::string& source,std::string& prepared,std::string& error){
 prepared.clear();error.clear();if(source.empty()||source.size()>3145728){error="The player script exceeds the console limit";return false;}
 Reader r(source);if(!r.Lex()){error=r.error;return false;}
 int outer=-1;for(int n=0;n<(int)r.t.size();n++){if(r.Is(n,"function")){outer=r.FunctionBody(n,(int)r.t.size());break;}}
 if(outer<0){error="Unsupported player wrapper";return false;}int limit=r.t[outer].match;std::vector<std::string> names;std::string body;
 for(int a=outer+1;a<limit;){int b=r.Statement(a,limit);if(b<=a||b>limit){error="Unsupported player statement";return false;}
  bool window=r.Is(a,"var")&&r.Is(a+1,"window")&&r.Is(a+2,"=")&&r.Is(a+3,"this");
  if(!window&&r.Keep(a,b)){body.append(source,r.t[a].first,r.t[b-1].last-r.t[a].first);body+='\n';r.Names(a,b,names);}
  a=b;
 }
 if(names.empty()||names.size()>12){error="No supported signature/stream transform found";return false;}
 std::string candidates;for(size_t n=0;n<names.size();n++){if(n)candidates+=',';candidates+=names[n];}
 const char* setup="var globalThis=this;var _yt360_result={};globalThis.XMLHttpRequest={prototype:{}};globalThis.document=Object.create(null);globalThis.navigator=Object.create(null);globalThis.self=this;globalThis.window=this;globalThis.location={hash:'',host:'www.youtube.com',hostname:'www.youtube.com',href:'https://www.youtube.com/watch?v=yt360',origin:'https://www.youtube.com',password:'',pathname:'/watch',port:'',protocol:'https:',search:'?v=yt360',username:''};\n";
 std::string decode="\n_yt360_result.decode=(function(){var candidates=["+candidates+"];return function(sig,n){var answer=null;for(var i=0;i<candidates.length;i++){try{var url=candidates[i]('https://www.youtube.com/watch?v=yt360','s',sig?encodeURIComponent(sig):undefined);url.set('n',n||undefined);var p=Object.getPrototypeOf(url),keys=Object.keys(p).concat(Object.getOwnPropertyNames(p));for(var j=0;j<keys.length;j++){var k=keys[j];if(k!=='constructor'&&k!=='set'&&k!=='get'&&k!=='clone'&&typeof url[k]==='function'){url[k]();break;}}var s=url.get('s'),value={sig:s?decodeURIComponent(s):'',n:url.get('n')||''};if(sig&&!value.sig||n&&!value.n)continue;if(answer&&(answer.sig!==value.sig||answer.n!==value.n))throw Error('Ambiguous transform results');answer=value;}catch(e){if(e.message==='Ambiguous transform results')throw e;}}if(!answer)throw Error('Stream transform failed');return answer;};})();\n";
 prepared=setup+source.substr(0,r.t[outer].last)+body+decode+source.substr(r.t[limit].first);return true;
}
}
