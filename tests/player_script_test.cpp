#include "PlayerScript.h"
#include "PlayerSource.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstdlib>
int checks=0;
void Check(bool ok,const char* label){checks++;if(!ok){std::cerr<<"FAILED: "<<label<<"\n";std::exit(1);}}
std::string Read(const char* path){std::ifstream f(path);std::stringstream data;data<<f.rdbuf();return data.str();}
int main(int argc,char** argv){
 if(argc!=2&&argc!=3){std::cerr<<"Usage: player-script-tests helper-directory/ [public-player.js]\n";return 2;}
 std::string e,p,s,n;
 // This is a synthetic fixture, not a redistributed Google player script.
 const std::string source="(function(global){var window=this;var unused='braces } and // text';var pattern=/[{}]\\/x/g;function U(s){this.v={s:s};}U.prototype.set=function(k,v){this.v[k]=v;};U.prototype.get=function(k){return this.v[k];};U.prototype.transform=function(){if(this.v.s)this.v.s=this.v.s.split('').reverse().join('');if(this.v.n)this.v.n='new-'+this.v.n;};function Make(a,b,s){var q=new U(s);q.set('alr','yes');return q;}window.sideEffectThatMustNotRun();})(this);";
 YT360::DukScript engine(argv[1]);Check(engine.Prepare(source,p,e),"preprocess strings regex and nested functions");
 Check(p.find("sideEffectThatMustNotRun")==std::string::npos,"drop top-level initialization calls");
 Check(engine.Load(p,e)&&engine.Decode("abc","old",s,n,e)&&s=="cba"&&n=="new-old","execute extracted signature and n transforms");
 Check(engine.Decode("","old",s,n,e)&&s.empty()&&n=="new-old","support n-only direct stream URLs");
 Check(!engine.Decode(std::string(8193,'s'),"",s,n,e),"reject oversized transform inputs");
 engine.Reset();Check(!engine.Decode("abc","old",s,n,e),"reset releases transform state");
 Check(!engine.Prepare("(function(){var a='unterminated;})()",p,e),"reject malformed strings");
 Check(!engine.Prepare("(function(){/* missing",p,e),"reject malformed comments");
 Check(!engine.Prepare("(function(){var a=(]})()",p,e),"reject mismatched delimiters");
 Check(!engine.Prepare("(function(){var a=`new syntax`;})()",p,e),"unsupported syntax fails with an error");
 Check(!engine.Prepare(std::string(3145729,'x'),p,e),"bound source size");
 Check(!engine.Load(std::string(4194305,'x'),e),"bound prepared cache size");
 Check(engine.Load("var _yt360_result={decode:function(){return null;}};",e)&&!engine.Decode("abc","",s,n,e),"malformed result fails without crashing the host");
 Check(engine.Load("var _yt360_result={decode:function(){while(true){}}};",e)&&!engine.Decode("abc","",s,n,e)&&e.find("execution timeout")!=std::string::npos,"interrupt a nonterminating stream transform");
 if(argc==3){
  const std::string raw=Read(argv[2]);bool ready=!raw.empty()&&engine.Prepare(raw,p,e);if(!ready)std::cerr<<e<<"\n";Check(ready,"prepare current public Google player");
  Check(engine.Load(p,e)&&engine.Decode("abcdefghijklmnopqrstuvwxyz0123456789","abcdefghijklmnopqrstuvwxyz0123456789",s,n,e),"execute current Google transforms locally");
  Check(s=="654321szyxwvut9rqponmlkjihgfed"&&n=="czpZ69Z40clUe59ul8OW6rioT3fRQ09","match independent ejs reference results for current player");
  Check(engine.Decode("","abcdefghijklmnopqrstuvwxyz0123456789",s,n,e)&&n=="czpZ69Z40clUe59ul8OW6rioT3fRQ09","transform actual current n-only direct URL");
  Check(engine.Decode("abcdefghijklmnopqrstuvwxyz0123456789","",s,n,e)&&s=="654321szyxwvut9rqponmlkjihgfed","transform actual current signature-only URL");
  std::cout<<"Current player: "<<raw.size()<<" source bytes; "<<p.size()<<" prepared bytes; "<<engine.PeakBytes()<<" peak JavaScript heap bytes\n";
 }
 std::cout<<checks<<" player source, decoder and execution-limit checks passed\n";
}
