#!/usr/bin/env python3
"""Independent wire producer plus real 1080p/fMP4 reconstruction and decode.
No Google account, downloaded video, proof-token service, or Xbox is used.
"""
import base64,json,struct,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def var(n):
    b=bytearray()
    while n>127:b.append((n&127)|128);n>>=7
    b.append(n);return bytes(b)
def pb(fields):
    out=b''
    for k,v in fields:
        if isinstance(v,int):out+=var(k<<3)+var(v)
        else:out+=var((k<<3)|2)+var(len(v))+v
    return out
def uv(n):
    if n<128:return bytes([n])
    for length,bits,marker in [(2,6,128),(3,5,192),(4,4,224)]:
        if n<(1<<(bits+8*(length-1))):return bytes([marker|(n&((1<<bits)-1))])+int(n>>bits).to_bytes(length-1,'little')
    return b'\xf0'+n.to_bytes(4,'little')
def ump(kind,data):return uv(kind)+uv(len(data))+data
def fmt(itag):return pb([(1,itag)])
def metadata(itag,last):return ump(42,pb([(1,b'jNQXAC9IVRw'),(2,fmt(itag)),(3,6000),(4,last),(5,b'video/mp4; codecs="avc1.640028"' if itag==137 else b'audio/mp4; codecs="mp4a.40.2"')]))
def segment(itag,header,seq,start,duration,data,init=False,video=b'jNQXAC9IVRw',compression=0):
    h=pb([(1,header),(2,video),(3,itag),(7,compression),(8,int(init)),(9,seq),(11,start),(12,duration),(13,fmt(itag)),(14,len(data))])
    return ump(20,h)+ump(21,bytes([header])+data)+ump(22,bytes([header]))
def split(path):
    data=path.read_bytes();at=0;initial=b'';chunks=[];current=b''
    while at<len(data):
        length,kind=struct.unpack_from('>I4s',data,at);assert length>=8 and at+length<=len(data)
        box=data[at:at+length];at+=length
        if kind in (b'ftyp',b'moov'):initial+=box
        elif kind==b'moof':
            if current:chunks.append(current)
            current=box
        elif kind==b'mdat':current+=box
        elif kind==b'mfra':pass
        else:
            if current:current+=box
            else:initial+=box
    if current:chunks.append(current)
    return initial,chunks
def fields(data):
    at=0;out={}
    def number():
        nonlocal at
        n=0;shift=0
        while True:
            c=data[at];at+=1;n|=(c&127)<<shift
            if c<128:return n
            shift+=7;assert shift<70
    while at<len(data):
        key=number();wire=key&7;key>>=3
        if wire==0:v=number()
        elif wire==2:n=number();v=data[at:at+n];at+=n
        else:raise AssertionError(wire)
        out.setdefault(key,[]).append(v)
    return out
def main():
    with tempfile.TemporaryDirectory(prefix='youtube360-sabr-') as td:
        d=Path(td)
        run=lambda args:subprocess.run(args,check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        run(['ffmpeg','-v','error','-f','lavfi','-i','testsrc2=size=1920x1080:rate=30','-t','6','-an','-c:v','libx264','-preset','ultrafast','-crf','28','-g','60','-bf','0','-movflags','+frag_keyframe+empty_moov+default_base_moof',str(d/'video.mp4')])
        run(['ffmpeg','-v','error','-f','lavfi','-i','sine=frequency=440:sample_rate=48000','-t','6','-ac','2','-vn','-c:a','aac','-b:a','128k','-frag_duration','2000000','-movflags','+empty_moov+default_base_moof',str(d/'audio.mp4')])
        vi,vs=split(d/'video.mp4');ai,aus=split(d/'audio.mp4');assert len(vs)==3 and len(aus)>=3
        (d/'framing.bin').write_bytes(b''.join(uv(n) for n in [0,127,128,16383,16384,2097151,2097152,268435455,268435456,0xffffffff]))
        init=metadata(137,len(vs)-1)+metadata(140,len(aus)-1)+segment(137,0,0,0,0,vi,True)+segment(140,1,0,0,0,ai,True)
        for n in range(3):
            data=(init if n==0 else b'')+segment(137,2,n,n*2000,2000,vs[n])
            if n<2:data+=segment(140,3,n,n*2000,2000,aus[n])
            else:
                for k in range(n,len(aus)):data+=segment(140,3,k,k*2000,2000,aus[k])
            (d/f'response{n}.ump').write_bytes(data)
        (d/'expected-video.mp4').write_bytes(vi+b''.join(vs));(d/'expected-audio.mp4').write_bytes(ai+b''.join(aus))
        (d/'seek.ump').write_bytes(init+segment(137,2,2,4000,2000,vs[2])+segment(140,3,2,4000,2000,aus[2]))
        (d/'wrong-video.ump').write_bytes(segment(137,0,0,0,0,vi,True,video=b'AAAAAAAAAAA'))
        (d/'compressed.ump').write_bytes(segment(137,0,0,0,0,vi,True,compression=1))
        (d/'protection.ump').write_bytes(ump(58,pb([(1,3),(2,5)])))
        (d/'foreign-redirect.ump').write_bytes(ump(43,pb([(1,b'https://example.com/videoplayback')])) )
        (d/'empty.ump').write_bytes(ump(30,b''));(d/'backoff.ump').write_bytes(ump(35,pb([(4,250),(7,b'server-cookie')])))
        (d/'player.json').write_text(json.dumps({'playabilityStatus':{'status':'OK'},'videoDetails':{'videoId':'jNQXAC9IVRw','title':'Generated test','lengthSeconds':'6'},'playerConfig':{'mediaCommonConfig':{'mediaUstreamerRequestConfig':{'videoPlaybackUstreamerConfig':base64.urlsafe_b64encode(b'\1\2\3\4').decode()}}},'streamingData':{'serverAbrStreamingUrl':'https://r1.googlevideo.com/videoplayback?sabr=1','adaptiveFormats':[{'itag':137,'width':1920,'height':1080,'fps':30,'bitrate':4000000,'mimeType':'video/mp4; codecs="avc1.640028"'},{'itag':140,'audioChannels':2,'bitrate':128000,'mimeType':'audio/mp4; codecs="mp4a.40.2"'}]}}))
        exe=ROOT/'build/sabr-test';exe.parent.mkdir(exist_ok=True)
        run(['g++','-std=c++03','-O2','-I'+str(ROOT/'src'),'-I'+str(ROOT/'vendor'),str(ROOT/'tests/sabr_test.cpp'),str(ROOT/'src/YouTubeClient.cpp'),'-o',str(exe)])
        result=subprocess.run([str(exe),str(d)],check=True,capture_output=True,text=True);print(result.stdout,end='')
        native=ROOT/'build/sabr-native-test'
        run(['g++','-std=c++11','-O2','-pthread','-I'+str(ROOT/'src'),'-I'+str(ROOT/'vendor'),str(ROOT/'tests/sabr_native_test.cpp'),str(ROOT/'src/YouTubeClient.cpp'),'-o',str(native)])
        result=subprocess.run([str(native),str(d)],check=True,capture_output=True,text=True,timeout=15);print(result.stdout,end='')
        (ROOT/'sabr-native-results.txt').write_text(result.stdout)
        req=fields((d/'request.pb').read_bytes());abr=fields(req[1][0]);assert abr[16]==[1080] and abr[28]==[2000] and fields(req[16][0])[1]==[140] and fields(req[17][0])[1]==[137]
        assert req[5]==[b'\1\2\3\4'] and len(req[2])==2 and len(req[3])==2
        seek=fields((d/'seek-request.pb').read_bytes());assert seek[4]==[4000]
        probe=json.loads(run(['ffprobe','-v','error','-show_entries','stream=width,height,r_frame_rate,codec_name','-of','json',str(d/'received-video.mp4')]).stdout);assert probe['streams'][0]['width']==1920 and probe['streams'][0]['height']==1080
        video=run(['ffmpeg','-v','error','-i',str(d/'received-video.mp4'),'-an','-f','framemd5','-']).stdout
        original=run(['ffmpeg','-v','error','-i',str(d/'expected-video.mp4'),'-an','-f','framemd5','-']).stdout
        assert video==original and len([l for l in video.splitlines() if l and not l.startswith(b'#')])==180
        run(['ffmpeg','-v','error','-i',str(d/'received-audio.mp4'),'-vn','-f','null','-'])
        print('Independent protobuf inspection passed; 180 reconstructed 1920x1080 AVC frames and stereo AAC decoded on host. Xbox/Google live HD remains unverified.')
if __name__=='__main__':main()
