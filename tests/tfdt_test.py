"""Exercise the production legacy MOV tfdt reader with an in-memory AVIO adapter."""
from pathlib import Path
import re,subprocess
root=Path(__file__).resolve().parents[1]
source=(root/'native-source/libraries/ffmpeg/libavformat/mov.c').read_text()
function=re.search(r'static int mov_read_tfdt\(.*?\n}\n',source,re.S).group(0)
prefix=r'''
#include <stdint.h>
#include <limits.h>
#include <assert.h>
#include <stdio.h>
#define AVERROR_INVALIDDATA -1
typedef struct {int64_t track_end;int64_t time_offset;} MOVStreamContext;
typedef struct {int id;MOVStreamContext* priv_data;} AVStream;
typedef struct {unsigned nb_streams;AVStream** streams;} AVFormatContext;
typedef struct {unsigned track_id;} MOVFragment;
typedef struct {AVFormatContext* fc;MOVFragment fragment;} MOVContext;
typedef struct {int64_t size;} MOVAtom;
typedef struct {const unsigned char* data;unsigned size,at;int eof_reached;} AVIOContext;
static unsigned avio_r8(AVIOContext* p){if(p->at==p->size){p->eof_reached=1;return 0;}return p->data[p->at++];}
static unsigned avio_rb24(AVIOContext* p){unsigned n=avio_r8(p);n=n*256+avio_r8(p);return n*256+avio_r8(p);}
static unsigned avio_rb32(AVIOContext* p){unsigned n=avio_rb24(p);return n*256+avio_r8(p);}
static uint64_t avio_rb64(AVIOContext* p){uint64_t n=avio_rb32(p);return (n<<32)|avio_rb32(p);}
'''
main=r'''
int main(void){
 MOVStreamContext video={7,123},audio={9,456};AVStream vs={11,&video},as={22,&audio};AVStream* streams[]={&vs,&as};AVFormatContext fc={2,streams};MOVContext c={&fc,{11}};
 const unsigned char v0[]={0,0,0,0,0,0,0x5d,0xc0};AVIOContext p={v0,sizeof(v0),0,0};MOVAtom atom={8};
 assert(mov_read_tfdt(&c,&p,atom)==0&&video.track_end==24000&&audio.track_end==9&&video.time_offset==123);
 const unsigned char v1[]={1,0,0,0,0,0,0,1,0,0,0,42};p=(AVIOContext){v1,sizeof(v1),0,0};atom.size=12;c.fragment.track_id=22;
 assert(mov_read_tfdt(&c,&p,atom)==0&&audio.track_end==4294967338LL&&video.track_end==24000);
 p=(AVIOContext){v1,sizeof(v1),0,0};atom.size=8;assert(mov_read_tfdt(&c,&p,atom)<0);
 p=(AVIOContext){v1,8,0,0};atom.size=12;assert(mov_read_tfdt(&c,&p,atom)<0);
 p=(AVIOContext){v0,sizeof(v0),0,0};atom.size=8;c.fragment.track_id=33;assert(mov_read_tfdt(&c,&p,atom)<0);
 const unsigned char unknown[]={2,0,0,0,0,0,0,42};p=(AVIOContext){unknown,sizeof(unknown),0,0};c.fragment.track_id=11;assert(mov_read_tfdt(&c,&p,atom)<0);
 const unsigned char huge[]={1,0,0,0,255,255,255,255,255,255,255,255};p=(AVIOContext){huge,sizeof(huge),0,0};atom.size=12;assert(mov_read_tfdt(&c,&p,atom)<0);
 puts("7 production fragmented-MP4 timestamp checks passed (host AVIO adapter)");return 0;
}
'''
out=root/'build/tfdt-host';out.mkdir(exist_ok=True,parents=True)
(out/'tfdt.c').write_text(prefix+function+main)
subprocess.run(['gcc','-std=c99','-O2',str(out/'tfdt.c'),'-o',str(out/'tfdt-test')],check=True)
subprocess.run([str(out/'tfdt-test')],check=True)
