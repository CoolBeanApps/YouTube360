#!/usr/bin/env python3
"""Compile the integrated PowerPC sources with the user's installed XDK."""
from pathlib import Path
import argparse,subprocess,os,sys,json,hashlib,re
from build_update_helper import build as build_update_helper
from configure_xex import configure
p=argparse.ArgumentParser();p.add_argument('--xdk',type=Path,required=True);p.add_argument('--wibo',type=Path,required=True);p.add_argument('--linker',type=Path,required=True);p.add_argument('--jobs',type=int,default=4);a=p.parse_args()
root=Path(__file__).resolve().parents[1];src=root/'native-source';out=root/'build';out.mkdir(exist_ok=True)
xdk=a.xdk.resolve();wibo=a.wibo.resolve();linker=a.linker.resolve();env=os.environ.copy();env['WIBO_PRECOMMIT_RW_RESERVATIONS']='1';env['WIBO_PATH']=str(xdk/'bin/win32')
for name in ['bin/win32/cl.exe','bin/win32/imagexex.exe','include/xbox/xtl.h','lib/xbox/xboxkrnl.lib']:
 if not (xdk/name).is_file():raise SystemExit('Missing XDK file: '+name)
common=['--source',str(src),'--xdk',str(xdk),'--wibo',str(wibo)]
subprocess.run([sys.executable,str(root/'scripts/wibo_compile.py')]+common+['--out',str(out/'objects'),'--jobs',str(a.jobs)],env=env,check=True)
subprocess.run([sys.executable,str(root/'scripts/wibo_link.py')]+common+['--linker',str(linker),'--objects',str(out/'objects'),'--out',str(out/'link')],env=env,check=True)
win=lambda s:'Z:'+str(s).replace('/','\\')
raw=out/'YouTube360-raw.xex'
subprocess.run([str(wibo),str(xdk/'bin/win32/imagexex.exe'),'/NOLOGO','/IN:'+win(out/'link/Jellyfin360.exe'),'/OUT:'+win(raw)],env=env,check=True)
report=configure(raw,out/'default.xex',title_id=0x59543336)
updater=src/'xbmc360/youtube360/updates'
version_header=(updater/'UpdateVersion.h').read_text()
version,channel=(re.search(r'^#define '+key+r' "([^"]+)"$',version_header,re.M)[1]
                 for key in ('YT360_VERSION','YT360_BUILD_CHANNEL'))
_,helper_report=build_update_helper(src,xdk,out/'update-helper',wibo,linker)
report.update(application='YouTube360',version=version,channel=channel,
              helper_sha256=helper_report['xex_sha256'],console_tested=False,
              youtube_playback_verified=False,google_login_verified=False,
              previous_version_console_playback_confirmed='0.4.0 at 360p (user report)',
              adaptive_1080p_console_verified=False,
              xex_sha256=hashlib.sha256((out/'default.xex').read_bytes()).hexdigest())
changed=['xbmc360/guilib/windows/YouTubeSubscriptions.inc','xbmc360/guilib/windows/YouTubeAsync.inc','xbmc360/guilib/windows/YouTubeEngagement.inc','xbmc360/guilib/windows/YouTubeComments.inc','libraries/ffmpeg/libavformat/mov.c','xbmc360/filesystem/FileFactory.cpp','xbmc360/cores/DVDPlayer/DVDInputStreams/DVDInputStreamFile.cpp','xbmc360/cores/DVDPlayer/DVDInputStreams/DVDInputStreamFile.h','xbmc360/cores/DVDPlayer/DVDDemuxers/DVDDemuxFFmpeg.cpp','xbmc360/xbmc360.vcxproj','xbmc360/cores/DVDPlayer/DVDDemuxers/DVDFactoryDemuxer.cpp','xbmc360/cores/DVDPlayer/DVDDemuxers/DVDFactoryDemuxer.h','xbmc360/cores/DVDPlayer/DVDPlayer.cpp','xbmc360/guilib/windows/GUIWindowHome.h','xbmc360/guilib/windows/GUIWindowHome.cpp','xbmc360/jellyfin360/JellyfinDirectory.cpp','xbmc360/jellyfin360/Protocol.cpp','xbmc360/filesystem/CurlFile.cpp','xbmc360/ButtonTranslator.cpp','xbmc360/utils/Splash.cpp','xbmc360/xbox/Network.cpp','libraries/libcurl/lib/vtls/mbedtls.c','libraries/libcurl/lib/vtls/mbedtls_trust_file.h','libraries/libcurl/lib/urldata.h','libraries/libcurl/mbedTLS/include/mbedtls/config-xbox360.h','libraries/libcurl/mbedTLS/library/entropy_poll_xbox360.c']
report.update(sabr_supported=True,sabr_vod_live_media_verified=False,sabr_1080p_host_fragment_decode_verified=True,video_max_fps=30,video_4k_supported=False,rating_and_playlist_live_account_verified=False,async_metadata_host_verified=True,oauth_client_registered=False,subscription_live_account_verified=False,qr_login_host_state_verified=True)
changed.append('xbmc360/Application.cpp')
client_sources=list((src/'xbmc360/youtube360').glob('*'))+list(updater.glob('*'))+[src/name for name in changed]
report['client_source_sha256']={f.relative_to(src).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in client_sources if f.is_file()}
runtime=['skins/PM3.HD/YouTubeComments.xml','skins/PM3.HD/JellyfinDebug.xml','skins/PM3.HD/VideoFullScreen.xml','skins/PM3.HD/Home.xml','skins/PM3.HD/JellyfinLoading.xml','skins/PM3.HD/JellyfinControls.xml','skins/PM3.HD/DialogOK.xml','skins/PM3.HD/DialogSelect.xml','skins/PM3.HD/DialogKeyboard.xml','skins/PM3.HD/JellyfinOptions.xml','media/splash.png','system/keymap.xml']
runtime += [str(f.relative_to(src)) for f in (src/'system/youtube360').glob('*') if f.is_file()]
runtime += [str(f.relative_to(src)) for f in (src/'skins/PM3.HD/media').glob('yt-*.png')]
report['runtime_files_sha256']={name:hashlib.sha256((src/name).read_bytes()).hexdigest() for name in runtime}
for name in ('settings.xml','sources.xml'):
 report['runtime_files_sha256']['system/youtube360/initial-'+name]=hashlib.sha256((src/name).read_bytes()).hexdigest()
(out/'build.json').write_text(json.dumps(report,indent=2)+'\n');print('Built '+str(out/'default.xex'))
